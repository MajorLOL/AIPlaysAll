/*  Shiny Hunt - Safari Zone
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cmath>
#include <QString>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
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
#include "VideoGames/PokemonFRLG/PokemonFRLG_Settings.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStory.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryMemory.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStorySmallRoom.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryTools.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryWords.h"
#include "AIPlaysAll/AIPlaysAll_Language.h"
#include "AIPlaysAll/AIPlaysAll_ShinyClip.h"
#include "AIPlaysAll/AIPlaysAll_TurnInPlace.h"
#include "PokemonFRLG_ShinyHunt-SafariZone.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace std::chrono_literals;
using AIPlaysAll::tr_ui;


ShinyHuntSafariZone_Descriptor::ShinyHuntSafariZone_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonFRLG:ShinyHuntSafariZone",
        Pokemon::STRING_POKEMON + " FRLG", "Shiny Hunt - Safari Zone",
        "",
        "Pay for a Safari Game, walk to the place you choose, and hunt there without using up its steps.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct ShinyHuntSafariZone_Descriptor::Stats : public StatsTracker{
    Stats()
        : encounters(m_stats["Encounters"])
        , shinies(m_stats["Shinies"])
        , games(m_stats["Safari Games"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Encounters");
        m_display_order.emplace_back("Shinies");
        m_display_order.emplace_back("Safari Games");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& encounters;
    std::atomic<uint64_t>& shinies;
    std::atomic<uint64_t>& games;       //  Paid.
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> ShinyHuntSafariZone_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


//  The moves of the hunt, in buttons and looks at the screen.
class ShinyHuntSafariZone::GameIO final : public SafariGame{
public:
    GameIO(
        ShinyHuntSafariZone& program, SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        WildHunt& hunt, StoryRuntime& rt, const SafariSpot& spot
    )
        : m_program(program)
        , m_env(env)
        , m_console(env.console)
        , m_context(context)
        , m_hunt(hunt)
        , m_rt(rt)
        , m_spot(spot)
        , m_stats(env.current_stats<ShinyHuntSafariZone_Descriptor::Stats>())
        , m_counters{m_stats.encounters, m_stats.shinies, m_stats.errors}
    {
        //  The battles on the AutoStory's walks: it runs from them (always in
        //  the Safari Zone), listens for a shiny, and tells it here at the
        //  battle's menu. With "shiny_stop" the battle is left as it is.
        m_rt.catch_shinies = false;
        m_rt.battle.wild_run = true;
        m_rt.battle.shiny_stop = true;
        m_rt.battle.shiny_seen = [this](const std::string&, const std::string&){
            m_shiny_on_the_way = true;
            m_counters.shinies++;
            //  (False: a species that is not to stop for.)
            m_rt.battle.shiny_stop = m_hunt.met(true);
        };
        m_rt.on_battle = [this]{
            if (!m_shiny_on_the_way){
                m_counters.encounters++;
                m_hunt.passed();
            }
            m_shiny_on_the_way = false;
            m_rt.battle.shiny_stop = true;
        };
    }

    virtual std::optional<HuntTile> look(const std::string& map, HuntTile expected) override{
        if (map == SAFARI_GATE_MAP && !in_small_room()){
            return std::nullopt;
        }
        //  (Right after a battle the picture still fades in.)
        return hunt_look(m_console, m_context, map, expected, 4, map == m_spot.map ? 5 : 2);
    }
    virtual SafariEvent unclear() override{
        if (look(SAFARI_GATE_MAP, SAFARI_GATE_OUT)){
            return left_zone();
        }
        if (text_is_up(1000ms)){
            return read_text();
        }
        return event(hunt_unclear(m_console, m_context, m_hunt, m_counters));
    }

    virtual bool join() override{
        send_status();
        walk_to_counter();
        //  "Welcome to the SAFARI ZONE!", 500 for a game: YES, the SAFARI
        //  BALLs, and in.
        story_cutscene(m_rt, 4000ms, 90000ms, true, "Join the Safari Game");
        m_rt.facing = DPAD_NONE;
        if (hunt_look(m_console, m_context, SAFARI_START_MAP, SAFARI_START, 4, 6)){
            m_stats.games++;
            m_env.update_stats();
            m_rt.in_safari = true;
            m_rt.safari_over = false;
            m_rt.safari_balls_used = 0;
            return true;
        }
        if (look(SAFARI_GATE_MAP, SAFARI_GATE_OUT)){
            return false;
        }
        fail("After paying for the Safari Game, the player is neither in the Safari Zone nor in its gate house.");
    }

    virtual SafariEvent walk_in() override{
        const StoryScript& script = autostory_routes();
        m_rt.in_safari = true;
        m_rt.safari_over = false;
        m_rt.facing = DPAD_NONE;

        //  Listens as long as the walk lasts: a battle can start at any step.
        struct Listening{
            StoryRuntime& rt;
            Listening(StoryRuntime& p_rt) : rt(p_rt){
                rt.shiny_watch.reset(new StoryShinyWatch(rt.console, rt.context));
            }
            ~Listening(){
                rt.shiny_watch.reset();
            }
        } listening(m_rt);
        try{
            for (const StoryStep* step : safari_route(script, m_spot)){
                switch (step->type){
                case StepType::WALK:
                    walk_leg(m_rt, script, step->leg);
                    break;
                case StepType::TALK_YES:
                    story_talk_answer(m_rt, true, step->label);
                    story_cutscene(m_rt, 0ms, 60000ms, false, step->label);
                    break;
                case StepType::WAIT:
                    pbf_wait(m_context, Milliseconds(step->p0));
                    m_context.wait_for_all_requests();
                    break;
                default:
                    fail(std::string("The way to ") + m_spot.map + " has a step that this program does not know.");
                }
                if (m_rt.safari_over){
                    return read_text();
                }
            }
        }catch (const StoryShinyLeft&){
            return SafariEvent::SHINY;
        }catch (OperationFailedException&){
            //  A game that was nearly over when the program started: its last
            //  step was on the way, and the walk cannot go on in the text.
            if (!m_rt.safari_over){
                throw;
            }
            return read_text();
        }
        m_context.wait_for_all_requests();
        return SafariEvent::DONE;
    }

    virtual SafariEvent step(DpadPosition direction) override{
        return after(hunt_step(m_console, m_context, direction));
    }

    virtual SafariEvent hunt(bool leftright) override{
        send_status();
        const SafariEvent ret = m_spot.fishing ? fish() : turn(leftright);
        if (ret == SafariEvent::DONE){
            m_stats.errors++;
            m_env.update_stats();
        }
        return ret;
    }

    virtual void log(const std::string& text) override{
        m_console.log(text, COLOR_BLUE);
    }
    [[noreturn]] virtual void fail(const std::string& text) override{
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::SEND_ERROR_REPORT, text, m_console);
    }
    [[noreturn]] virtual void fail_setup(const std::string& text) override{
        throw UserSetupError(m_console.logger(), text);
    }

private:
    void send_status(){
        send_program_status_notification(m_env, m_program.NOTIFICATION_STATUS_UPDATE);
    }

    static SafariEvent event(HuntBattle battle){
        switch (battle){
        case HuntBattle::OVER:      return SafariEvent::BATTLE;
        case HuntBattle::SHINY:     return SafariEvent::SHINY;
        default:                    return SafariEvent::DONE;
        }
    }
    SafariEvent after(HuntMove move){
        switch (move){
        case HuntMove::BATTLE:
            return event(hunt_battle(m_console, m_context, m_hunt, m_counters));
        case HuntMove::TEXT:
            return read_text();
        default:
            return SafariEvent::DONE;
        }
    }

    bool in_small_room(){
        for (int c = 0; c < 3; c++){
            m_context.wait_for_all_requests();
            VideoSnapshot frame = m_console.video().snapshot();
            if (frame){
                const ImageViewRGB32 game = extract_box_reference(*frame.frame, GameSettings::instance().GAME_BOX);
                if (AutoStorySmallRoom::black_sides(
                    game.data(), game.width(), game.height(), game.bytes_per_row()
                ) == AutoStorySmallRoom::Sides::BLACK){
                    return true;
                }
            }
            pbf_wait(m_context, 200ms);
        }
        return false;
    }
    bool text_is_up(Milliseconds longest){
        WhiteDialogWatcher text(COLOR_RED);
        m_context.wait_for_all_requests();
        return wait_until(m_console, m_context, longest, {text}) == 0;
    }

    SafariEvent left_zone(){
        m_rt.in_safari = false;
        m_rt.safari_over = false;
        m_rt.facing = DPAD_NONE;
        return SafariEvent::OVER;
    }
    //  A text in the Safari Zone is the loudspeaker: "Time's up!". The rest of
    //  the scene is in the gate house. Read through with B.
    SafariEvent read_text(){
        m_rt.safari_over = false;
        const bool battle = story_cutscene(m_rt, 3000ms, 60000ms, false, "A text in the Safari Zone");
        m_rt.facing = DPAD_NONE;
        if (battle){
            return event(hunt_unclear(m_console, m_context, m_hunt, m_counters));
        }
        return look(SAFARI_GATE_MAP, SAFARI_GATE_OUT) ? left_zone() : SafariEvent::DONE;
    }

    //  In the gate house: onto the row in front of the counter, where the
    //  attendant speaks to the player.
    void walk_to_counter(){
        HuntTile at{4, 6};
        for (int c = 0; c < 15; c++){
            const std::optional<HuntTile> now = look(SAFARI_GATE_MAP, at);
            if (now){
                at = *now;
                if (at.x < 3 || at.x > 5){
                    fail("The player stands behind the counter of the Safari Zone's gate house.");
                }
            }else if (text_is_up(500ms)){
                return;
            }else{
                continue;
            }
            //  The row is y = 3, and it is stepping onto it that counts.
            const HuntMove move = hunt_step(m_console, m_context, at.y <= 3 ? DPAD_DOWN : DPAD_UP);
            if (move == HuntMove::TEXT || text_is_up(at.y == 4 ? 1500ms : 100ms)){
                return;
            }
        }
        fail("Nobody at the counter of the Safari Zone speaks to the player.");
    }

    SafariEvent turn(bool leftright){
        int ret;
        {
            BlackScreenWatcher black(COLOR_RED);
            AdvanceBattleDialogWatcher battle_text(COLOR_RED);
            WhiteDialogWatcher text(COLOR_RED);
            m_context.wait_for_all_requests();
            ret = run_until<ProControllerContext>(
                m_console, m_context,
                [=](ProControllerContext& context){
                    AIPlaysAll::turn_in_place(context, leftright, 60000ms);
                },
                {black, battle_text, text}
            );
        }
        switch (ret){
        case 0:
        case 1:     return after(HuntMove::BATTLE);
        case 2:     return after(HuntMove::TEXT);
        default:    return SafariEvent::DONE;
        }
    }

    SafariEvent fish(){
        //  The water is above. (Facing it already, this only bumps into it.)
        const SafariEvent turned = after(hunt_turn(m_console, m_context, DPAD_UP));
        if (turned != SafariEvent::DONE){
            return turned;
        }
        int ret;
        try{
            ret = fish_encounter(m_console, m_context, std::chrono::seconds(120));
        }catch (OperationFailedException&){
            if (!in_overworld(m_console, m_context)){
                throw;
            }
            m_console.log("No battle started. Still on the map.", COLOR_RED);
            ret = -1;
        }
        return ret < 0
            ? SafariEvent::DONE
            : event(hunt_count_and_run(m_console, m_context, m_hunt, m_counters, ret == 1));
    }

private:
    ShinyHuntSafariZone& m_program;
    SingleSwitchProgramEnvironment& m_env;
    ConsoleHandle& m_console;
    ProControllerContext& m_context;
    WildHunt& m_hunt;
    StoryRuntime& m_rt;
    const SafariSpot& m_spot;
    ShinyHuntSafariZone_Descriptor::Stats& m_stats;
    const HuntCounters m_counters;
    bool m_shiny_on_the_way = false;
};


ShinyHuntSafariZone::~ShinyHuntSafariZone(){
    SPOT.remove_listener(*this);
    GAME_VERSION.remove_listener(*this);
}
ShinyHuntSafariZone::ShinyHuntSafariZone()
    : HOW_TO(
        "<b>Before you start:</b> text speed Fast and the game's sound on (a shiny is heard). Stand in the gate house "
        "of the Safari Zone in Fuchsia City, right behind the door. Have money for the Safari Games (500 each) and "
        "room for a Pokémon in the party or the boxes."
        "<br><br>"
        "The program joins a Safari Game, walks to the place you choose, and turns in place in the grass (or fishes) "
        "until a wild Pokémon comes. It runs from every one that isn't shiny. Turning and fishing take no steps, so "
        "one game usually lasts for the whole hunt. If the game ends all the same, it joins the next one."
        "<br><br>"
        "At a shiny it stops in the battle: throw the Safari Balls yourself. Nothing runs away as long as you choose "
        "nothing. The program never saves the game, so save before you start."
        "<br><br>"
        "Experimental: not tried on a Switch yet."
    )
    , GAME_VERSION(
        "<b>Game Version:</b>",
        {
            {GameVersion::FIRERED,      "firered",      "FireRed"},
            {GameVersion::LEAFGREEN,    "leafgreen",    "LeafGreen"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        GameVersion::FIRERED
    )
    , SPOT(
        "<b>Place:</b>",
        {
            {Spot::CENTER,          "center",           "Center, in the grass"},
            {Spot::EAST,            "east",             "East, in the grass"},
            {Spot::NORTH,           "north",            "North, in the grass (needs Surf)"},
            {Spot::WEST,            "west",             "West, in the grass (needs Surf)"},
            {Spot::CENTER_FISHING,  "center-fishing",   "Center, fishing with the Super Rod"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Spot::CENTER
    )
    , ODDS("")
    , MAX_GAMES(
        "<b>Safari Games at most:</b><br>Each one costs 500. The program stops when it has paid for this many.",
        LockMode::LOCK_WHILE_RUNNING,
        10, 1, 999
    )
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
    PA_ADD_OPTION(GAME_VERSION);
    PA_ADD_OPTION(SPOT);
    PA_ADD_STATIC(ODDS);
    PA_ADD_OPTION(MAX_GAMES);
    PA_ADD_OPTION(SPECIES_TALLY);
    PA_ADD_OPTION(PACE);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);

    ShinyHuntSafariZone::on_config_value_changed(this);
    GAME_VERSION.add_listener(*this);
    SPOT.add_listener(*this);
}

void ShinyHuntSafariZone::on_config_value_changed(void*){
    ODDS.set_text(spot_text(chosen_spot(), GAME_VERSION == GameVersion::LEAFGREEN));
}

const SafariSpot& ShinyHuntSafariZone::chosen_spot() const{
    switch ((Spot)SPOT){
    case Spot::EAST:            return safari_spot("east");
    case Spot::NORTH:           return safari_spot("north");
    case Spot::WEST:            return safari_spot("west");
    case Spot::CENTER_FISHING:  return safari_spot("center-fishing");
    default:                    return safari_spot("center");
    }
}

std::string ShinyHuntSafariZone::spot_text(const SafariSpot& spot, bool leafgreen){
    QString text = tr_ui("Wild Pokémon here: %1.").arg(
        QString::fromStdString(hunt_species_text(safari_species(spot, leafgreen)))
    );
    if (spot.fishing){
        text += "<br>" + tr_ui("Register the Super Rod to SELECT (the - button) before you start.");
    }else{
        const int per_hour = (int)std::lround(safari_per_hour(spot, leafgreen) / 10) * 10;
        text += "<br>" + tr_ui("About %1 battles an hour. Worked out, not timed on a console yet.").arg(per_hour);
    }
    if (spot.surf){
        text += "<br>" + tr_ui("The way there goes over the water: a Pokémon in the party must know Surf.");
    }
    return text.toStdString();
}


void ShinyHuntSafariZone::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    const SafariSpot& spot = chosen_spot();
    const int max_games = (int)(uint16_t)MAX_GAMES;
    //  Enough pictures a second for the clip of a shiny.
    AIPlaysAll::ShinyClipScope shiny_clip(env.console);

    //  The AutoStory's walks. (It reads a few words on them. Where it has no
    //  words in the game's language it goes by the boxes on the screen.)
    const Language language = SPECIES_TALLY.enabled() ? (Language)SPECIES_TALLY.LANGUAGE : Language::English;
    StoryRuntime rt(env.console, context);
    rt.standalone = true;
    story_set_language(story_language_supported(language) ? language : Language::English);
    rt.segment_id = "Shiny Hunt - Safari Zone";
    rt.has_dex = true;
    rt.verify_walking = true;
    rt.party_order_final = true;
    story_check_memory_at_start(rt);
    story_memory_reset();

    home_black_border_check(env.console, context);
    WildHunt hunt(env, context, "ShinyHunt-SafariZone", SPECIES_TALLY, PACE, NOTIFICATION_STATUS_UPDATE, NOTIFICATION_SHINY);

    env.log("Hunting in the Safari Zone: " + spot.name + ".", COLOR_BLUE);
    GameIO game(*this, env, context, hunt, rt, spot);
    SafariHunt safari(game, spot, max_games);

    std::string message;
    switch (safari.run()){
    case SafariEnd::SHINY:
        break;
    case SafariEnd::ALL_GAMES:
        message = "No shiny in " + std::to_string(safari.games()) + " Safari Games. That is as many as you allowed.";
        break;
    case SafariEnd::NOT_JOINED:
        message =
            "The Safari Zone did not let the player in: a game costs 500, and there must be room for a Pokémon in the "
            "party or the boxes. Safari Games paid: " + std::to_string(safari.games()) + ".";
        break;
    }
    if (!message.empty()){
        env.log(message, COLOR_ORANGE);
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, message);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



namespace{

class Test_ShinyHuntSafariZoneOptions : public UnitTest{
public:
    Test_ShinyHuntSafariZoneOptions()
        : UnitTest("PokemonFRLG::ShinyHuntSafariZoneOptions")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        ShinyHuntSafariZone program;
        for (const SafariSpot& spot : safari_spots()){
            //  Each place is a choice of the page, saved by its name.
            JsonObject saved;
            saved["SPOT"] = spot.slug;
            program.load_json(std::move(saved));
            const JsonValue json = program.to_json();
            const JsonObject* object = json.to_object();
            const std::string* value = object == nullptr ? nullptr : object->get_string("SPOT");
            if (value == nullptr || *value != spot.slug){
                return spot.slug + " is not a choice of the page";
            }
            for (const bool leafgreen : {false, true}){
                const std::string text = ShinyHuntSafariZone::spot_text(spot, leafgreen);
                logger.log(text);
                if (text.find("%1") != std::string::npos ||
                    (text.find("Surf") != std::string::npos) != spot.surf ||
                    (text.find("SELECT") != std::string::npos) != spot.fishing
                ){
                    return "The text of " + spot.slug + ": " + text;
                }
            }
        }
        return true;
    }
};

}

void add_tests_ShinyHuntSafariZone(UnitTestDatabase& database){
    database.add<Test_ShinyHuntSafariZoneOptions>();
}



}
}
}
