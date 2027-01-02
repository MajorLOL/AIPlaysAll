/*  Shiny Hunt - Latios / Latias
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <optional>
#include "Common/Cpp/Exceptions.h"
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
#include "PokemonRSE_RoamerLogic.h"
#include "PokemonRSE_RoamerMapsData.h"
#include "PokemonRSE_RoamerMapsDataRS.h"
#include "PokemonRSE_RoamerReset.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using namespace Pokemon;


RoamerReset_Descriptor::RoamerReset_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonRSE:RoamerReset",
        STRING_POKEMON + " RSE", "Shiny Hunt - Latios / Latias",
        "",
        "Reset before the TV after the Hall of Fame until the Latios or Latias that roams is shiny.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct RoamerReset_Descriptor::Stats : public StatsTracker{
    Stats()
        : resets(m_stats["Resets"])
        , looked_at(m_stats["Looked at"])
        , others(m_stats["Other Pokemon"])
        , not_found(m_stats["Not Found"])
        , shinies(m_stats["Shinies"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Resets");
        m_display_order.emplace_back("Looked at");
        m_display_order.emplace_back("Other Pokemon", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Not Found", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Shinies");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& looked_at;
    std::atomic<uint64_t>& others;
    std::atomic<uint64_t>& not_found;
    std::atomic<uint64_t>& shinies;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> RoamerReset_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


RoamerReset::RoamerReset()
    : HOW_TO(
        "<b>For games in English.</b> The Latios or Latias that roams is made once, when you watch the TV at home "
        "after the Hall of Fame. So the program resets to a save before that, watches the TV, flies to Mauville "
        "City and looks for it in the grass of Route 118.<br><br>"
        "<b>Where to save:</b><br>"
        "Emerald: in your bedroom, on the tile below the stairs, before you go down for the first time after the "
        "Hall of Fame.<br>"
        "Ruby and Sapphire: downstairs, after the talk with Dad, right in front of the TV and facing it, before "
        "you watch it.<br><br>"
        "<b>What you need:</b><br>"
        "- Text speed Fast and the game's sound on (a shiny is heard).<br>"
        "- A first Pokémon of level 36 to 40: the Repels then keep all other wild Pokémon away. With the ability "
        "Illuminate, or in Emerald Arena Trap, a search is shorter.<br>"
        "- A Pokémon with Fly, and Mauville City and Slateport City visited.<br>"
        "- For Route 118: a Pokémon with Surf, and the trainers between Mauville City and the Berry Master's house "
        "on Route 123 beaten.<br>"
        "- Max Repels as the first item of the bag, 10 or more.<br>"
        "- A Master Ball. It flees in its first turn, so the program stops at a shiny before that: throw the ball "
        "yourself.<br><br>"
        "<b>This is a very long hunt.</b> One try takes about 10 minutes, because the program has to find it first. "
        "With 1 shiny in 8192 that is about 8 weeks without a break, on average. On mGBA the program reads in the "
        "game's memory whether it is shiny, so a try takes about a minute and a half: about 9 days.<br><br>"
        "The program never saves the game.<br><br>"
        "Experimental: not tried on a Switch yet."
    )
    , TARGET(
        "<b>Game and target:</b><br>"
        "In Emerald your answer to the TV decides. In Ruby it is always Latios, in Sapphire always Latias.",
        {
            {Target::EMERALD_LATIAS,    "emerald-latias",   "Emerald: Latias (red)"},
            {Target::EMERALD_LATIOS,    "emerald-latios",   "Emerald: Latios (blue)"},
            {Target::RUBY,              "ruby-latios",      "Ruby: Latios"},
            {Target::SAPPHIRE,          "sapphire-latias",  "Sapphire: Latias"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Target::EMERALD_LATIAS
    )
    , PLAYER(
        "<b>You play as:</b>",
        {
            {Player::BOY,   "boy",  "Boy"},
            {Player::GIRL,  "girl", "Girl"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Player::BOY
    )
    , PLACE(
        "<b>Where to look:</b><br>"
        "On Route 118 a search takes about a minute less. If that does not work with your save, the program "
        "continues on Route 110 by itself.",
        {
            {Place::ROUTE_118,  "route-118",    "Route 118, with Surf"},
            {Place::ROUTE_110,  "route-110",    "Route 110, without Surf"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Place::ROUTE_118
    )
    , FLY_SLOT(
        "<b>" + STRING_POKEMON + " with Fly:</b><br>"
        "Its place in the party, 1 to 6.",
        LockMode::LOCK_WHILE_RUNNING,
        2, 1, 6
    )
    , MOVES_ABOVE_FLY(
        "<b>Field moves above Fly:</b><br>"
        "Open the menu of that Pokémon in the party: how many moves (Cut, Surf, ...) are above FLY? SUMMARY does "
        "not count.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 3
    )
    , MAX_REPELS(
        "<b>Max Repels per try:</b><br>"
        "The most that the program uses in one search. They are back after the reset. 0: none, and searches take "
        "longer.",
        LockMode::LOCK_WHILE_RUNNING,
        10, 0, 99
    )
    , RESET_WAIT(true, true)    //  Emerald replays the same random numbers after every reset.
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
    PA_ADD_OPTION(TARGET);
    PA_ADD_OPTION(PLAYER);
    PA_ADD_OPTION(PLACE);
    PA_ADD_OPTION(FLY_SLOT);
    PA_ADD_OPTION(MOVES_ABOVE_FLY);
    PA_ADD_OPTION(MAX_REPELS);
    PA_ADD_OPTION(PACE);
    PA_ADD_OPTION(RESET_PICTURES);
    PA_ADD_OPTION(RESET_WAIT);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}


namespace{


using AIPlaysAll::FrlgMemory::PartyMon;


struct RoamerSetup{
    bool emerald = true;
    bool latios = false;
    bool girl = false;
    int fly_slot = 1;
    int moves_above_fly = 0;
    int max_repels = 0;
    //  On Route 118, else on Route 110. Changed when that does not work.
    bool route_118 = true;
};

//  A Max Repel works for 250 steps. A few more, as the game does not count every
//  step: it refuses the next one while one works.
constexpr int REPEL_STEPS = 253;

enum class RoamerEnd{
    NOT_SHINY,
    SHINY,
    OTHER_SHINY,    //  Another wild one.
    NOT_FOUND,
};

//  A battle that ends the try is on the screen: out of the walk, too.
struct RoamerMet{
    RoamerEnd end;
};


//  One try, from the save to the battle.
class RoamerTry{
public:
    RoamerTry(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        RoamerSetup& setup, AIPlaysAll::ResetPictures& pictures, std::atomic<uint64_t>& others
    )
        : m_env(env)
        , m_context(context)
        , m_setup(setup)
        , m_pictures(pictures)
        , m_others(others)
        , m_story{
            env.console, context, setup.emerald ? StoryGame::EMERALD : StoryGame::RUBY_SAPPHIRE,
            RoamerRoute::script(), AutoStory::Starter::TREECKO, 50, 0
        }
    {
        m_story.game = setup.emerald ? StoryGame::EMERALD : StoryGame::RUBY_SAPPHIRE;
        m_story.fight = [this](const std::string&, bool){
            battle();
        };
        m_story.watch_battle = [this](const std::string&){
            battle();
        };
    }

    //  After that it roams. On mGBA it is known then.
    void make_it_roam();
    const std::optional<PartyMon>& known() const{ return m_known; }
    bool known_shiny() const{ return m_known && AIPlaysAll::gen3_shiny_value(*m_known) < 8; }

    RoamerEnd find_it();

private:
    //  The player stands at the start of this walk.
    void stands_at(RoamerRoute::Leg leg, DpadPosition facing);
    bool is_free();
    bool through_door(DpadPosition direction, Milliseconds hold);

    void watch_tv_emerald();
    void watch_tv_ruby_sapphire();
    void answer_tv(int cursor);
    void leave_home();
    void walk(RoamerRoute::Leg leg);
    //  "cursor": from where the player is now on the map of Hoenn.
    struct CursorMove{
        DpadPosition direction;
        int count;
    };
    void fly_to(const std::string& city, const std::vector<CursorMove>& cursor);
    //  From Littleroot Town to the grass.
    void go_to_route_110(const std::vector<CursorMove>& cursor);
    //  False: no Surf.
    bool go_to_route_118();
    bool start_surf();
    void use_repel();
    //  In and out of the gate, or of the Berry Master's house: it goes to
    //  another route both times.
    void visit_gate();
    void visit_house();
    void through_building(const std::string& building);
    void battle();

private:
    SingleSwitchProgramEnvironment& m_env;
    ProControllerContext& m_context;
    RoamerSetup& m_setup;
    AIPlaysAll::ResetPictures& m_pictures;
    std::atomic<uint64_t>& m_others;
    Story m_story;

    std::optional<PartyMon> m_known;
    int m_repels = 0;
    bool m_needs_repel = true;
    int m_repel_steps = 0;
    bool m_leftright = true;
};


void RoamerTry::stands_at(RoamerRoute::Leg leg, DpadPosition facing){
    const PokemonFRLG::StoryLeg& walk = m_story.script.leg(leg);
    const StoryTile tile{walk.start_map, walk.start_x, walk.start_y};
    m_story.at = tile;
    m_story.planned = tile;
    m_story.facing = facing;
    m_story.just_seen = true;
}

bool RoamerTry::is_free(){
    return start_menu_opens(m_env.console, m_context, StartMenuState::FULL);
}

bool RoamerTry::through_door(DpadPosition direction, Milliseconds hold){
    for (int tries = 0; tries < 3; tries++){
        m_context.wait_for_all_requests();
        pbf_press_dpad(m_context, direction, hold, 0ms);
        if (wait_fade(m_story, 2500ms)){
            return true;
        }
        m_env.log("No door there. Trying again.", COLOR_ORANGE);
    }
    return false;
}


void RoamerTry::answer_tv(int cursor){
    for (int tries = 0; tries < 8; tries++){
        if (cursor < 0){
            //  Not in this picture. In the next ones neither: answered.
            int seen = -1;
            for (int look = 0; look < 3 && seen < 0; look++){
                m_story.wait(150ms);
                const VideoSnapshot frame = m_story.snapshot();
                seen = frame ? tv_question_cursor(*frame.frame) : -1;
            }
            if (seen < 0){
                return;
            }
            cursor = seen;
        }
        //  RED is Latias, BLUE is Latios.
        if (cursor == (m_setup.latios ? 1 : 0)){
            m_env.log(cursor == 0 ? "The question on the TV: RED." : "The question on the TV: BLUE.", COLOR_BLUE);
            m_story.press(BUTTON_A, 100ms, 300ms);
        }else{
            m_story.dpad(m_setup.latios ? DPAD_DOWN : DPAD_UP, 80ms, 250ms);
        }
        const VideoSnapshot frame = m_story.snapshot();
        cursor = frame ? tv_question_cursor(*frame.frame) : -1;
    }
    m_story.fail("The question on the TV could not be answered.");
}

void RoamerTry::watch_tv_emerald(){
    //  Down the stairs. The scene starts by itself.
    if (!through_door(DPAD_UP, 700ms)){
        m_story.fail(
            "The player did not go down the stairs: is the save in the bedroom, on the tile below the stairs?"
        );
    }

    const WallClock deadline = current_time() + 240000ms;
    WallClock last_words = current_time();
    bool answered = false;
    while (current_time() < deadline){
        const VideoSnapshot frame = m_story.snapshot();
        if (!frame){
            m_story.wait(100ms);
            continue;
        }
        if (!answered){
            const int cursor = tv_question_cursor(*frame.frame);
            if (cursor >= 0){
                answer_tv(cursor);
                answered = true;
                last_words = current_time();
                continue;
            }
        }
        if (words_shown(*frame.frame, StoryGame::EMERALD)){
            //  (B does nothing at the question.)
            m_story.press(BUTTON_B, 100ms, 250ms);
            last_words = current_time();
            continue;
        }
        //  Mom and Dad walk around in between.
        if (current_time() - last_words < (answered ? 1000ms : 3000ms)){
            m_story.wait(100ms);
            continue;
        }
        if (is_free()){
            if (answered){
                return;
            }
            throw UserSetupError(
                m_env.console,
                "The news about the flying " + STRING_POKEMON + " did not come on the TV.\n\n"
                "Save in your bedroom after the Hall of Fame, before you go down the stairs for the first time. "
                "After the news it is too late: then it already roams."
            );
        }
        last_words = current_time() - (answered ? 0ms : 1500ms);
    }
    m_story.fail("The scene with the TV did not end.");
}

void RoamerTry::watch_tv_ruby_sapphire(){
    //  A opens the text of the TV: then START does nothing.
    bool reads = false;
    for (int tries = 0; tries < 3 && !reads; tries++){
        m_story.press(BUTTON_A, 100ms, 700ms);
        reads = !is_free();
    }
    if (!reads){
        throw UserSetupError(
            m_env.console,
            "The TV did not turn on.\n\n"
            "Save downstairs, after the talk with Dad, right in front of the TV and facing it."
        );
    }
    //  B reads on, and does not turn the TV on again.
    const WallClock deadline = current_time() + 90000ms;
    do{
        for (int k = 0; k < 4; k++){
            m_story.press(BUTTON_B, 100ms, 300ms);
        }
        if (is_free()){
            return;
        }
    }while (current_time() < deadline);
    m_story.fail("The news on the TV did not end.");
}

void RoamerTry::make_it_roam(){
    if (m_setup.emerald){
        watch_tv_emerald();
    }else{
        watch_tv_ruby_sapphire();
    }

    m_known = read_roamer(m_env.console, m_context.controller());
    if (!m_known){
        if (AIPlaysAll::can_read_gen3_memory(m_context.controller())){
            m_env.log("The game's memory shows none that roams. Looking for it all the same.", COLOR_ORANGE);
        }
        return;
    }
    m_env.log(
        std::string(m_known->national == 380 ? "Latias" : "Latios") + " roams now: " +
        AIPlaysAll::gen3_details(*m_known) + ".",
        COLOR_BLUE
    );
    if (m_known->national != (m_setup.latios ? 381 : 380)){
        m_story.fail("The wrong one roams. Is the right game chosen on the page?");
    }
}


void RoamerTry::leave_home(){
    const RoamerRoute::Leg leg = m_setup.emerald
        ? m_setup.girl ? RoamerRoute::LEAVE_GIRLS_HOUSE : RoamerRoute::LEAVE_BOYS_HOUSE
        : m_setup.girl ? RoamerRoute::LEAVE_GIRLS_HOUSE_RS : RoamerRoute::LEAVE_BOYS_HOUSE_RS;
    stands_at(leg, DPAD_UP);
    walk_leg(m_story, leg);
    if (m_setup.emerald){
        //  PROF. BIRCH waits outside, and takes the player to his lab.
        SceneOptions options;
        options.max_time = 120000ms;
        const SceneResult scene = play_scene(m_story, "The National Pokedex", options);
        if (scene.words){
            stands_at(RoamerRoute::LEAVE_LAB, DPAD_NONE);
            walk_leg(m_story, RoamerRoute::LEAVE_LAB);
        }
    }
    if (!wait_until_free(m_env.console, m_context, StartMenuState::FULL, 20000ms)){
        m_story.fail("The player did not get out into Littleroot Town.");
    }
}

void RoamerTry::walk(RoamerRoute::Leg leg){
    walk_leg(m_story, leg);
    m_repel_steps += RoamerRoute::steps(leg);
    if (m_repel_steps >= REPEL_STEPS){
        m_needs_repel = true;
    }
}

void RoamerTry::fly_to(const std::string& city, const std::vector<CursorMove>& cursor){
    //  Emerald has SUMMARY on top, Ruby and Sapphire have it below the moves.
    const int line = m_setup.moves_above_fly + (m_setup.emerald ? 1 : 0);
    for (int tries = 0; tries < 3; tries++){
        if (!open_party(m_env.console, m_context, StartMenuState::FULL)){
            continue;
        }
        for (int c = 1; c < m_setup.fly_slot; c++){
            m_story.dpad(DPAD_DOWN, 80ms, 200ms);
        }
        m_story.press(BUTTON_A, 100ms, 500ms);
        for (int c = 0; c < line; c++){
            m_story.dpad(DPAD_DOWN, 80ms, 200ms);
        }
        m_story.press(BUTTON_A, 100ms, 0ms);
        if (wait_fade(m_story, 3000ms)){
            m_story.wait(1000ms);
            for (const CursorMove& move : cursor){
                for (int c = 0; c < move.count; c++){
                    m_story.dpad(move.direction, 50ms, 250ms);
                }
            }
            m_story.press(BUTTON_A, 100ms, 0ms);
            if (wait_fade(m_story, 5000ms)){
                if (!wait_until_free(m_env.console, m_context, StartMenuState::FULL, 40000ms)){
                    m_story.fail("The flight to " + city + " did not end.");
                }
                return;
            }
        }
        m_env.log("No flight. Closing all menus and trying again.", COLOR_ORANGE);
        pbf_mash_button(m_context, BUTTON_B, 5000ms);
        m_context.wait_for_all_requests();
    }
    m_story.fail(
        "The program could not fly to " + city + ". Are the place of the " + STRING_POKEMON +
        " with Fly and the number of field moves above it right?"
    );
}

void RoamerTry::go_to_route_110(const std::vector<CursorMove>& cursor){
    fly_to("Slateport City", cursor);
    m_story.maps = nullptr;
    if (m_needs_repel){
        use_repel();
    }
    stands_at(RoamerRoute::SLATEPORT_TO_GRASS, DPAD_DOWN);
    walk(RoamerRoute::SLATEPORT_TO_GRASS);
}

bool RoamerTry::go_to_route_118(){
    fly_to("Mauville City", {{DPAD_RIGHT, 4}, {DPAD_UP, 5}});
    m_story.maps = m_setup.emerald ? &RoamerMapsData::MAP_SET : &RoamerMapsDataRS::MAP_SET;
    use_repel();
    stands_at(RoamerRoute::MAUVILLE_TO_SHORE, DPAD_DOWN);
    walk(RoamerRoute::MAUVILLE_TO_SHORE);
    if (!start_surf()){
        return false;
    }
    stands_at(RoamerRoute::SHORE_TO_GRASS, DPAD_RIGHT);
    m_story.just_seen = false;
    walk(RoamerRoute::SHORE_TO_GRASS);
    return true;
}

bool RoamerTry::start_surf(){
    //  The shore is on the right. Without a Pokemon that knows Surf, or without
    //  the badge for it, A does nothing there.
    for (int tries = 0; tries < 3; tries++){
        m_story.dpad(DPAD_RIGHT, 80ms, 300ms);
        m_story.press(BUTTON_A, 100ms, 0ms);
        bool words = false;
        bool asked = false;
        const WallClock deadline = current_time() + 8000ms;
        WallClock last_words = current_time();
        while (current_time() < deadline && !asked && current_time() - last_words < 1500ms){
            const VideoSnapshot frame = m_story.snapshot();
            if (frame && words_shown(*frame.frame, m_story.game)){
                words = true;
                last_words = current_time();
                asked = question_shown(*frame.frame, m_story.game);
            }
            if (!asked){
                m_story.wait(100ms);
            }
        }
        if (!asked){
            if (words){
                pbf_mash_button(m_context, BUTTON_B, 2000ms);
                m_context.wait_for_all_requests();
            }
            continue;
        }
        answer_question(m_story, true);
        //  "... used SURF!", the Pokemon over the whole screen, and onto the
        //  water.
        const WallClock on_water = current_time() + 20000ms;
        while (current_time() < on_water){
            const VideoSnapshot frame = m_story.snapshot();
            if (frame && words_shown(*frame.frame, m_story.game)){
                m_story.press(BUTTON_B, 100ms, 250ms);
                last_words = current_time();
                continue;
            }
            if (current_time() - last_words >= 2000ms && is_free()){
                return true;
            }
            m_story.wait(100ms);
        }
        m_story.fail("The player did not get onto the water.");
    }
    return false;
}

void RoamerTry::use_repel(){
    m_needs_repel = false;
    if (m_repels >= m_setup.max_repels){
        return;
    }
    m_repels++;
    m_repel_steps = 0;
    m_env.log("Max Repel " + std::to_string(m_repels) + ".");
    if (!open_start_menu(m_env.console, m_context, StartMenuState::FULL, StartMenuSlot::BAG)){
        return;
    }
    m_story.press(BUTTON_A, 100ms, 2200ms);
    //  The first item, and USE, the first line of its menu. (While one works,
    //  the game refuses the next.)
    m_story.press(BUTTON_A, 100ms, 700ms);
    m_story.press(BUTTON_A, 100ms, 900ms);
    pbf_mash_button(m_context, BUTTON_B, 4000ms);
    m_context.wait_for_all_requests();
    if (!wait_until_free(m_env.console, m_context, StartMenuState::FULL, 15000ms)){
        m_story.fail("The bag did not close.");
    }
}

void RoamerTry::through_building(const std::string& building){
    if (!through_door(DPAD_UP, 450ms)){
        m_story.fail("The player did not go into " + building + ".");
    }
    m_story.wait(500ms);
    if (!through_door(DPAD_DOWN, 800ms)){
        m_story.fail("The player did not come out of " + building + ".");
    }
    //  The game walks the player out of the door.
    m_story.wait(1200ms);
}

void RoamerTry::visit_gate(){
    walk(RoamerRoute::GRASS_TO_GATE);
    through_building("the gate of the Cycling Road");
    stands_at(RoamerRoute::GATE_TO_GRASS, DPAD_DOWN);
    walk(RoamerRoute::GATE_TO_GRASS);
}

void RoamerTry::visit_house(){
    walk(RoamerRoute::GRASS_TO_HOUSE);
    through_building("the Berry Master's house");
    stands_at(RoamerRoute::HOUSE_TO_GRASS, DPAD_DOWN);
    walk(RoamerRoute::HOUSE_TO_GRASS);
}


void RoamerTry::battle(){
    const bool shiny = handle_encounter(m_env.console, m_context, false);
    const VideoSnapshot screen = m_story.snapshot();
    if (screen){
        m_pictures.add(screen);
    }

    RoamerWild met = RoamerWild::UNREAD;
    if (const std::optional<PartyMon> wild = AIPlaysAll::read_gen3_opponent(m_env.console, m_context.controller())){
        met = wild->national == 380 || wild->national == 381 ? RoamerWild::ROAMER : RoamerWild::OTHER;
    }
    for (int tries = 0; tries < 4 && met == RoamerWild::UNREAD; tries++){
        if (const VideoSnapshot frame = m_story.snapshot()){
            const std::string text = read_text_box(*frame.frame, true);
            met = read_roamer_wild(text);
            m_env.log("Battle text: " + text);
        }
        if (met == RoamerWild::UNREAD){
            m_story.wait(300ms);
        }
    }

    if (shiny){
        throw RoamerMet{met == RoamerWild::OTHER ? RoamerEnd::OTHER_SHINY : RoamerEnd::SHINY};
    }
    switch (met){
    case RoamerWild::ROAMER:
        throw RoamerMet{RoamerEnd::NOT_SHINY};
    case RoamerWild::UNREAD:
        //  To count it could be wrong, and to go on could mean to look at the
        //  same one twice.
        m_story.fail("The name of the wild " + STRING_POKEMON + " could not be read. The game has to be in English.");
    case RoamerWild::TRAINER:
        //  No way to run from that.
        m_setup.route_118 = false;
        m_story.fail("A trainer on the way wants to battle. Beat the trainers there first, and save again.");
    case RoamerWild::OTHER:
        break;
    }

    m_others++;
    m_env.update_stats();
    m_needs_repel = true;
    flee_battle(m_env.console, m_context);
    m_story.facing = DPAD_NONE;
}


RoamerEnd RoamerTry::find_it(){
    try{
        leave_home();
        const WallClock start = current_time();
        //  One that is known to be shiny is looked for only once, and a trainer on
        //  the way would lose it: then where nobody is.
        bool route_118 = m_setup.route_118 && !known_shiny();
        if (!route_118){
            go_to_route_110({{DPAD_RIGHT, 4}});
        }else if (!go_to_route_118()){
            m_env.log(
                "No Surf: does a " + STRING_POKEMON + " of the party know it? Looking on Route 110 from now on.",
                COLOR_RED
            );
            m_setup.route_118 = false;
            route_118 = false;
            go_to_route_110({{DPAD_LEFT, 2}, {DPAD_DOWN, 4}});
        }
        //  Longer where the way to the door is longer.
        const Milliseconds turning = route_118 ? 11000ms : 8000ms;
        for (int visit = 1;; visit++){
            //  A second time after a battle: that one was no look at the route.
            for (int spin = 0; spin < 2; spin++){
                if (m_needs_repel){
                    use_repel();
                }
                BlackScreenWatcher battle_triggered(COLOR_RED);
                AdvanceBattleDialogWatcher battle_entered(COLOR_RED);
                m_context.wait_for_all_requests();
                const bool leftright = m_leftright;
                m_leftright = !m_leftright;
                const int ret = run_until<ProControllerContext>(
                    m_env.console, m_context,
                    [leftright, turning](ProControllerContext& ctx){
                        AIPlaysAll::turn_in_place(ctx, leftright, turning);
                    },
                    {battle_triggered, battle_entered}
                );
                m_story.facing = DPAD_NONE;
                m_story.just_seen = false;
                if (ret < 0){
                    break;
                }
                battle();
            }
            //  Known to be shiny: no reset would bring it back.
            if (!known_shiny() && current_time() - start > std::chrono::minutes(40)){
                m_env.log("Not found in 40 minutes.", COLOR_RED);
                return RoamerEnd::NOT_FOUND;
            }
            m_env.log(
                "Not here, visit " + std::to_string(visit) + ". " +
                (route_118 ? "Through the house on Route 123 and back." : "Through the gate and back.")
            );
            if (route_118){
                visit_house();
            }else{
                visit_gate();
            }
        }
    }catch (RoamerMet& met){
        return met.end;
    }
}


}


void RoamerReset::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    RoamerReset_Descriptor::Stats& stats = env.current_stats<RoamerReset_Descriptor::Stats>();
    //  AIPlaysAll: enough pictures a second for the clip of a shiny.
    AIPlaysAll::ShinyClipScope shiny_clip(env.console);

    const Target target = TARGET;
    RoamerSetup setup;
    setup.emerald = target == Target::EMERALD_LATIAS || target == Target::EMERALD_LATIOS;
    setup.latios = target == Target::EMERALD_LATIOS || target == Target::RUBY;
    setup.girl = PLAYER == Player::GIRL;
    setup.route_118 = PLACE == Place::ROUTE_118;
    setup.fly_slot = (uint8_t)FLY_SLOT;
    setup.moves_above_fly = (uint8_t)MOVES_ABOVE_FLY;
    setup.max_repels = (uint8_t)MAX_REPELS;

    shiny_sound_check(env.console, context);
    home_black_border_check(env.console, context);
    AIPlaysAll::HuntPace pace(env, PACE, NOTIFICATION_STATUS_UPDATE);
    AIPlaysAll::ResetPictures pictures(env.console, "RSE-RoamerReset", RESET_PICTURES);

    int failures = 0;
    int not_found = 0;
    bool found_on_118 = false;
    bool shiny = false;
    bool other = false;
    while (!shiny){
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);
        stats.errors += soft_reset(env.console, context, &RESET_WAIT);
        stats.resets++;
        env.update_stats();

        const bool route_118 = setup.route_118;
        RoamerTry one(env, context, setup, pictures, stats.others);
        RoamerEnd end = RoamerEnd::NOT_SHINY;
        try{
            one.make_it_roam();
            if (!one.known() || one.known_shiny()){
                end = one.find_it();
                found_on_118 = found_on_118 || (setup.route_118 && end != RoamerEnd::NOT_FOUND);
            }
            failures = 0;
        }catch (OperationFailedException& e){
            stats.errors++;
            env.update_stats();
            if (one.known_shiny()){
                //  A reset would throw it away.
                stats.shinies++;
                env.update_stats();
                send_program_notification(
                    env, NOTIFICATION_SHINY,
                    COLOR_YELLOW,
                    "A shiny one roams, but the program could not find it!",
                    {{"Now:", "Do not reset. Save the game yourself, and look for it."}, {"Why:", e.message()}}, "",
                    env.console.video().snapshot(),
                    true
                );
                throw;
            }
            //  Nothing was saved: a reset puts everything right, unless it goes wrong each time.
            failures++;
            if (route_118 && !found_on_118 && (failures >= 2 || !setup.route_118)){
                env.log("The way to Route 118 does not work. Looking on Route 110 from now on.", COLOR_RED);
                setup.route_118 = false;
                failures = 0;
            }
            if (failures >= 3){
                throw;
            }
            send_program_recoverable_error_notification(env, NOTIFICATION_ERROR_RECOVERABLE, e.message());
            continue;
        }

        if (end == RoamerEnd::NOT_FOUND){
            stats.not_found++;
            env.update_stats();
            if (++not_found >= 2){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "Not found in 40 minutes, twice in a row. Is the save from before the news on the TV, and is "
                    "the first " + STRING_POKEMON + " of the party at level 40 or lower?",
                    env.console
                );
            }
            continue;
        }
        not_found = 0;
        shiny = end != RoamerEnd::NOT_SHINY;
        other = end == RoamerEnd::OTHER_SHINY;
        stats.looked_at++;
        if (shiny){
            stats.shinies++;
        }
        pace.looked(shiny, other ? "" : setup.latios ? "latios" : "latias");
        env.update_stats();
    }

    send_program_notification(
        env, NOTIFICATION_SHINY,
        COLOR_YELLOW,
        "Shiny found!",
        {{"Hunt:", pace.result()}, {
            "Now:",
            other
                ? "This is another wild Pokemon, not the one that roams. Catch it yourself."
                : "Throw the Master Ball: it flees in its first turn."
        }}, "",
        env.console.video().snapshot(),
        true
    );
    AIPlaysAll::send_shiny_clip(env, env.console, NOTIFICATION_SHINY, "RSE-RoamerReset");

    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}


}
}
}
