/*  Stats Reset - Overworld
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Catches a legendary or a strong Pokemon of the overworld again and again until its stats,
 *  its nature and its mark are right. The game is saved once by the player, before the Pokemon
 *  is there. The stats and the mark of a Pokemon are made when it appears, so every try needs a
 *  new one: by the camp, by the flying taxi, or by the start of the game.
 */

#include <algorithm>
#include <set>
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/NintendoSwitch_Settings.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonSwSh/PokemonSwSh_Settings.h"
#include "VideoGames/PokemonSwSh/Commands/PokemonSwSh_Commands_DateSpam.h"
#include "VideoGames/PokemonSwSh/Inference/Battles/PokemonSwSh_BattleMenuDetector.h"
#include "VideoGames/PokemonSwSh/Inference/Battles/PokemonSwSh_StartBattleDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_BoxNatureDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_BoxShinySymbolDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_IvJudgeReader.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_MainMenuDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_YCommDetector.h"
#include "VideoGames/PokemonSwSh/Programs/OverworldBot/PokemonSwSh_OverworldMovement.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_BasicCatcher.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_BoxHelpers.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_EncounterHandler.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_GameEntry.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_MarkCheck.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_MenuNavigation.h"
#include "PokemonSwSh_StatsReset-Overworld.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


namespace{

//  The camp is always at row 1, col 1.
const size_t CAMP_APP_INDEX = 6;

//  In a row: no battle with the right Pokemon, and battles in which it was not caught.
//  Zapdos is hard to touch: many rides without a battle say nothing.
const size_t MAX_FAILURES = 5;
const size_t MAX_FAILURES_ZAPDOS = 15;
const size_t MAX_FAILED_CATCHES = 20;

//  How many times to let it appear before the game is started again. Articuno flies away if the
//  wrong one is touched, and Zapdos is often somewhere else.
const size_t TRIES_ARTICUNO = 5;
const size_t TRIES_ZAPDOS = 12;
const size_t TRIES_OTHERS = 3;

//  The cursor of the map is on the player. The place to fly to can be next to it.
const JoystickPosition MAP_NUDGES[] = {
    { 0,     0},
    {+0.25, +0.25},
    { 0,    +0.3},
    {+0.3,   0},
    { 0,    -0.3},
    {-0.3,   0},
    {-0.25, +0.25},
    {+0.25, -0.25},
    {-0.25, -0.25},
};

//  In the boxes: which Pokemon it is, below the name that the player can give.
const ImageFloatBox BOX_KIND(0.70, 0.100, 0.22, 0.040);

std::string names_of(const std::set<std::string>& slugs){
    std::string ret;
    for (const std::string& slug : slugs){
        ret += (ret.empty() ? "" : ", ") + slug;
    }
    return ret;
}

std::set<std::string> read_name(
    VideoStream& stream, Language language, const ImageFloatBox& box
){
    OverlayBoxScope overlay(stream.overlay(), box);
    VideoSnapshot screen = stream.video().snapshot();
    const OCR::StringMatchResult result = PokemonNameReader::instance().read_substring(
        stream.logger(), language, extract_box_reference(screen, box),
        OCR::BLACK_TEXT_FILTERS()
    );
    std::set<std::string> slugs;
    for (const auto& item : result.results){
        slugs.insert(item.second.token);
    }
    return slugs;
}

}



StatsResetOverworld_Descriptor::StatsResetOverworld_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSwSh:StatsResetOverworld",
        STRING_POKEMON + " SwSh", "Stats Reset - Overworld",
        "Programs/PokemonSwSh/StatsReset-Overworld.html",
        "Catch Galarian Articuno, Galarian Zapdos, Keldeo or a strong " + STRING_POKEMON + " of the wild again and again until its stats, nature and mark are right.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
struct StatsResetOverworld_Descriptor::Stats : public StatsTracker{
    Stats()
        : resets(m_stats["Resets"])
        , battles(m_stats["Battles"])
        , caught(m_stats["Caught"])
        , marks(m_stats["Marks"])
        , errors(m_stats["Errors"])
        , matches(m_stats["Matches"])
    {
        m_display_order.emplace_back(Stat("Resets"));
        m_display_order.emplace_back(Stat("Battles"));
        m_display_order.emplace_back(Stat("Caught"));
        m_display_order.emplace_back(Stat("Marks", HIDDEN_IF_ZERO));
        m_display_order.emplace_back(Stat("Errors", HIDDEN_IF_ZERO));
        m_display_order.emplace_back(Stat("Matches"));
    }

    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& caught;
    std::atomic<uint64_t>& marks;
    std::atomic<uint64_t>& errors;
    std::atomic<uint64_t>& matches;
};
std::unique_ptr<StatsTracker> StatsResetOverworld_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}



StatsResetOverworld::StatsResetOverworld()
    : m_about(
        "<b>What you need:</b><br>"
        "Exactly 5 " + STRING_POKEMON + " in your party, so that the one that is caught gets the last place. The boxes must show the judge.<br>"
        "The ball that you choose below. The program throws only that ball and does not attack, so the Master Ball is best: it comes back with every reset.<br>"
        "In the options of the game: Text Speed on Fast, Give Nicknames on Don't give, Autosave off. The icons of the menu in their first order. Turn off the internet clock of the Switch, or set Time Rollback to 0.<br>"
        "Save in the place that is described below. The program closes the game and starts it again for every try: what you did after saving is lost.<br>"
        "It never saves by itself. When it stops, the right one is in your party: save the game to keep it. It also stops at every shiny.<br>"
        "Not tested on a console yet."
    )
    , GO_HOME_WHEN_DONE(false)
    , LANGUAGE(
        "<b>Game Language:</b>",
        IV_READER().languages(),
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , TARGET(
        "<b>" + STRING_POKEMON + ":</b>",
        {
            {Target::ARTICUNO,      "articuno",     "Galarian Articuno"},
            {Target::ZAPDOS,        "zapdos",       "Galarian Zapdos"},
            {Target::KELDEO,        "keldeo",       "Keldeo"},
            {Target::COBALION,      "cobalion",     "Cobalion"},
            {Target::TERRAKION,     "terrakion",    "Terrakion"},
            {Target::VIRIZION,      "virizion",     "Virizion"},
            {Target::STRONG_SPAWN,  "strong-spawn", "A strong " + STRING_POKEMON + " that always stands in the same place"},
            {Target::ONLY_READ,     "only-read",    "Test: only read the one under the cursor of the boxes"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Target::ARTICUNO
    )
    , m_about_articuno(
        "<b>Galarian Articuno:</b><br>"
        "In Snowslide Slope, follow it until it lands and makes two copies of itself. Leave them or run from the battle, and save on that spot.<br>"
        "The program goes into the camp and out of it, so that a new Articuno comes, and then walks in small circles until it touches one. "
        "It can't see which of the three is the real one: after a wrong one it tries again. Expect several tries for each battle."
    )
    , m_about_zapdos(
        "<b>Galarian Zapdos:</b><br>"
        "Fly to East Lake Axewell in the Wild Area and save right there. You need the Rotom Bike.<br>"
        "The program flies to the same place again and again and rides in the direction below. "
        "Zapdos is not always there and runs away from you, so most rides miss it. "
        "Watch the first ones, and change the direction and the time if they go wrong."
    )
    , m_about_swords(
        "<b>Keldeo, Cobalion, Terrakion and Virizion:</b><br>"
        "Let it appear once and run from the battle. Then stand on the exact spot where it was and save. "
        "Keldeo is on the island in Ballimere Lake, and appears after a curry with the other three in your party.<br>"
        "The program goes into the camp and out of it: a new one appears on top of you and attacks."
    )
    , m_about_strong_spawn(
        "<b>A strong " + STRING_POKEMON + ":</b><br>"
        "Save on its spot, so that it attacks when the game starts. The page of <i>Shiny Hunt Autonomous - Strong Spawn</i> has the steps.<br>"
        "Or save so far away that it isn't there yet, and let the program walk to it with the direction and the time below. "
        "The Wailord of the Isle of Armor is one like that: save on the water, on your bike."
    )
    , m_about_only_read(
        "<b>Test:</b><br>"
        "Open the boxes and put the cursor on a " + STRING_POKEMON + ", best on one with a mark. The program reads its stats, nature and mark, writes them in the log and stops. It changes nothing."
    )
    , STRONG_SPAWN(
        "<b>Strong " + STRING_POKEMON + ":</b><br>Which one it is. The program runs from any other.",
        "Pokemon/Pokedex/Pokedex-National.json",
        "wailord"
    )
    , WALK_DIRECTION(
        "<b>Walk Direction:</b><br>Which way to hold the left stick to walk to the " + STRING_POKEMON + ".",
        WalkDirection_Database(),
        LockMode::LOCK_WHILE_RUNNING,
        WalkDirection::UP
    )
    , WALK_TIME(
        "<b>Walk Time:</b><br>How long to walk or ride after the game started. 0 = wait until it attacks.",
        LockMode::LOCK_WHILE_RUNNING,
        "0 ms"
    )
    , RIDE_DIRECTION(
        "<b>Ride Direction:</b><br>Which way to hold the left stick to ride to the " + STRING_POKEMON + ".",
        WalkDirection_Database(),
        LockMode::LOCK_WHILE_RUNNING,
        WalkDirection::UP_RIGHT
    )
    , RIDE_TIME(
        "<b>Ride Time:</b><br>How long to ride before the next flight.",
        LockMode::LOCK_WHILE_RUNNING,
        "12 s"
    )
    , GET_ON_BIKE(
        "<b>Get on the Bike:</b><br>Press + after the flight. Turn this off if you are already on the bike then.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , BALL_SELECT(
        "<b>Ball Select:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        "master-ball"
    )
    , HP("<b>HP:</b>")
    , ATTACK("<b>Attack:</b>", IvJudgeFilter::NoGood)
    , DEFENSE("<b>Defense:</b>")
    , SPATK("<b>Sp. Atk:</b>")
    , SPDEF("<b>Sp. Def:</b>")
    , SPEED("<b>Speed:</b>")
    , NATURE(
        "<b>Nature:</b><br>Only stop at this nature.",
        NatureCheckerFilter_Database(),
        LockMode::LOCK_WHILE_RUNNING,
        NatureCheckerFilter::Any
    )
    , MARK(
        "<b>Mark:</b><br>Only stop at one with this mark. The program looks in the summary, and only if the stats and the nature are right. Experimental: not tested on a console yet.",
        MarkFilter_Database(),
        LockMode::LOCK_WHILE_RUNNING,
        MarkFilter::ANYTHING
    )
    , NOTIFICATION_PROGRAM_FINISH("Program Finished", true, true, ImageAttachmentMode::JPG)
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
    , m_advanced_options(
        "<font size=4><b>Advanced Options:</b> You should not need to touch anything below here.</font>"
    )
    , AIRPLANE_MODE(
        "<b>Airplane Mode:</b><br>Enable if airplane mode is on.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , ENTER_CAMP_DELAY(
        "<b>Enter Camp Delay:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        "8000 ms"
    )
{
    PA_ADD_STATIC(m_about);
    PA_ADD_OPTION(START_LOCATION);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(TIME_ROLLBACK_HOURS);

    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(TARGET);
    PA_ADD_STATIC(m_about_articuno);
    PA_ADD_STATIC(m_about_zapdos);
    PA_ADD_STATIC(m_about_swords);
    PA_ADD_STATIC(m_about_strong_spawn);
    PA_ADD_STATIC(m_about_only_read);
    PA_ADD_OPTION(STRONG_SPAWN);
    PA_ADD_OPTION(WALK_DIRECTION);
    PA_ADD_OPTION(WALK_TIME);
    PA_ADD_OPTION(RIDE_DIRECTION);
    PA_ADD_OPTION(RIDE_TIME);
    PA_ADD_OPTION(GET_ON_BIKE);

    PA_ADD_OPTION(BALL_SELECT);
    PA_ADD_OPTION(HP);
    PA_ADD_OPTION(ATTACK);
    PA_ADD_OPTION(DEFENSE);
    PA_ADD_OPTION(SPATK);
    PA_ADD_OPTION(SPDEF);
    PA_ADD_OPTION(SPEED);
    PA_ADD_OPTION(NATURE);
    PA_ADD_OPTION(MARK);

    PA_ADD_OPTION(NOTIFICATIONS);

    PA_ADD_STATIC(m_advanced_options);
    PA_ADD_OPTION(AIRPLANE_MODE);
    PA_ADD_OPTION(ENTER_CAMP_DELAY);

    StatsResetOverworld::on_config_value_changed(this);
    TARGET.add_listener(*this);
}
StatsResetOverworld::~StatsResetOverworld(){
    TARGET.remove_listener(*this);
}
void StatsResetOverworld::on_config_value_changed(void* object){
    const Target target = TARGET;
    auto show = [](ConfigOption& option, bool visible){
        option.set_visibility(visible ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    };
    show(m_about_articuno, target == Target::ARTICUNO);
    show(m_about_zapdos, target == Target::ZAPDOS);
    show(m_about_swords,
        target == Target::KELDEO || target == Target::COBALION ||
        target == Target::TERRAKION || target == Target::VIRIZION
    );
    show(m_about_strong_spawn, target == Target::STRONG_SPAWN);
    show(m_about_only_read, target == Target::ONLY_READ);

    show(STRONG_SPAWN, target == Target::STRONG_SPAWN);
    show(WALK_DIRECTION, target == Target::STRONG_SPAWN);
    show(WALK_TIME, target == Target::STRONG_SPAWN);
    show(RIDE_DIRECTION, target == Target::ZAPDOS);
    show(RIDE_TIME, target == Target::ZAPDOS);
    show(GET_ON_BIKE, target == Target::ZAPDOS);
    show(BALL_SELECT, target != Target::ONLY_READ);
}


std::string StatsResetOverworld::target_slug() const{
    switch (TARGET){
    case Target::ARTICUNO:      return "articuno";
    case Target::ZAPDOS:        return "zapdos";
    case Target::KELDEO:        return "keldeo";
    case Target::COBALION:      return "cobalion";
    case Target::TERRAKION:     return "terrakion";
    case Target::VIRIZION:      return "virizion";
    case Target::STRONG_SPAWN:  return STRONG_SPAWN.slug();
    case Target::ONLY_READ:     return "";
    }
    return "";
}



bool StatsResetOverworld::wait_for_battle(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    const std::function<void(ProControllerContext& context)>& actions
) const{
    for (size_t attempts = 0; attempts < 3; attempts++){
        context.wait_for_all_requests();
        {
            StartBattleWatcher battle_start;
            StandardBattleMenuWatcher battle_menu(false);
            int ret = run_until<ProControllerContext>(
                env.console, context,
                [&](ProControllerContext& context){
                    actions(context);
                },
                {battle_start, battle_menu}
            );
            if (ret < 0){
                return false;
            }
            if (ret == 1){
                return true;
            }
        }
        //  A white screen or a text. This can be something else than a battle.
        env.log("Maybe a battle. Waiting for its menu...");
        StandardBattleMenuWatcher battle_menu(false);
        YCommIconWatcher overworld;
        int ret = wait_until(env.console, context, 45s, {battle_menu, overworld});
        if (ret == 0){
            return true;
        }
        if (ret < 0){
            return false;
        }
        env.log("It was not a battle.", COLOR_ORANGE);
    }
    return false;
}

void StatsResetOverworld::wait_for_overworld(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    std::chrono::seconds timeout
) const{
    context.wait_for_all_requests();
    YCommIconWatcher overworld;
    int ret = run_until<ProControllerContext>(
        env.console, context,
        [&](ProControllerContext& context){
            //  Text that is still open.
            pbf_wait(context, 3000ms);
            pbf_mash_button(context, BUTTON_B, timeout);
        },
        {overworld}
    );
    if (ret < 0){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "The Y-Comm icon of the overworld did not appear.",
            env.console
        );
    }
}

void StatsResetOverworld::open_menu_app(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    size_t app_index
) const{
    wait_for_overworld(env, context, 20s);
    for (size_t attempts = 0;; attempts++){
        pbf_press_button(context, BUTTON_X, 160ms, GameSettings::instance().OVERWORLD_TO_MENU_DELAY0);
        context.wait_for_all_requests();
        MainMenuWatcher menu;
        if (wait_until(env.console, context, 3s, {menu}) >= 0){
            break;
        }
        if (attempts >= 2){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "The menu did not open.",
                env.console
            );
        }
    }
    navigate_to_menu_app(env.console, context, app_index);
    pbf_press_button(context, BUTTON_A, 160ms, 0ms);
}


void StatsResetOverworld::enter_and_leave_camp(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context
) const{
    env.log("Into the camp and out of it.");
    open_menu_app(env, context, CAMP_APP_INDEX);
    pbf_wait(context, ENTER_CAMP_DELAY);
    if (AIRPLANE_MODE){
        pbf_press_button(context, BUTTON_A, 160ms, 800ms);
        pbf_press_button(context, BUTTON_A, 160ms, 800ms);
    }
    pbf_press_button(context, BUTTON_X, 160ms, 1000ms);
    pbf_press_dpad(context, DPAD_LEFT, 160ms, 400ms);
    pbf_press_button(context, BUTTON_A, 160ms, 0ms);
    context.wait_for_all_requests();
}

void StatsResetOverworld::fly_to_same_place(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context
){
    const size_t NUDGES = std::size(MAP_NUDGES);
    for (size_t attempts = 0; attempts < NUDGES; attempts++){
        const size_t index = (m_map_nudge + attempts) % NUDGES;
        env.log("Flying to the same place. Cursor of the map: " + std::to_string(index));
        open_menu_app(env, context, TOWN_MAP_APP_INDEX);
        pbf_wait(context, 3200ms);
        const JoystickPosition& nudge = MAP_NUDGES[index];
        if (nudge.x != 0 || nudge.y != 0){
            //  This moves the cursor of the map, not the camera.
            pbf_move_right_joystick(context, nudge, 160ms, 400ms);
        }
        context.wait_for_all_requests();

        BlackScreenWatcher black_screen;
        int ret = run_until<ProControllerContext>(
            env.console, context,
            [](ProControllerContext& context){
                pbf_mash_button(context, BUTTON_A, 3840ms);
                pbf_wait(context, 6000ms);
            },
            {black_screen}
        );
        if (ret == 0){
            m_map_nudge = index;
            context.wait_for(2000ms);
            wait_for_overworld(env, context, 40s);
            return;
        }
        env.log("No flight from there.", COLOR_ORANGE);
        pbf_mash_button(context, BUTTON_B, 3000ms);
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "Unable to fly to the same place. Save where the flying taxi puts you down, outside.",
        env.console
    );
}


bool StatsResetOverworld::meet(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    switch (TARGET){
    case Target::ZAPDOS:
        fly_to_same_place(env, context);
        return wait_for_battle(env, context, [&](ProControllerContext& context){
            if (GET_ON_BIKE){
                pbf_press_button(context, BUTTON_PLUS, 160ms, 1500ms);
            }
            const JoystickPosition stick = walk_direction_to_stick(RIDE_DIRECTION);
            //  B is the turbo of the bike.
            for (Milliseconds time = 0ms; time < RIDE_TIME.get(); time += 1000ms){
                pbf_controller_state(context, BUTTON_B, DPAD_NONE, stick, {0, 0}, 160ms);
                pbf_controller_state(context, BUTTON_NONE, DPAD_NONE, stick, {0, 0}, 840ms);
            }
            //  A battle that starts now is seen a moment later.
            pbf_wait(context, 3000ms);
        });

    case Target::STRONG_SPAWN:
        return wait_for_battle(env, context, [&](ProControllerContext& context){
            if (WALK_TIME.get() > 0ms){
                pbf_move_left_joystick(context, walk_direction_to_stick(WALK_DIRECTION), WALK_TIME, 0ms);
                for (size_t c = 0; c < 5; c++){
                    pbf_press_button(context, BUTTON_LCLICK, 160ms, 1500ms);
                    move_in_circle_up(context, c % 2 == 0);
                    pbf_wait(context, 500ms);
                }
            }
            pbf_wait(context, 30s);
        });

    default:
        //  Articuno flies to its place and needs a push. The others attack by themselves.
        enter_and_leave_camp(env, context);
        return wait_for_battle(env, context, [](ProControllerContext& context){
            pbf_wait(context, 10s);
            for (size_t c = 0; c < 10; c++){
                move_in_circle_up(context, c % 2 == 0);
                move_in_circle_down(context, c % 2 == 0);
                pbf_wait(context, 1500ms);
            }
            pbf_wait(context, 3000ms);
        });
    }
}


bool StatsResetOverworld::is_right_pokemon(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context
) const{
    context.wait_for_all_requests();
    for (size_t attempts = 0; attempts < 3; attempts++){
        context.wait_for(500ms);
        const std::set<std::string> names = read_name(env.console, LANGUAGE, {0.76, 0.04, 0.15, 0.044});
        if (names.empty()){
            continue;
        }
        if (names.contains(target_slug())){
            return true;
        }
        env.log("Another " + STRING_POKEMON + ": " + names_of(names), COLOR_RED);
        return false;
    }
    //  Catching it does no harm, and the boxes show what it is.
    env.log("Could not read which " + STRING_POKEMON + " this is.", COLOR_ORANGE);
    return true;
}


bool StatsResetOverworld::find_pokemon(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context
){
    StatsResetOverworld_Descriptor::Stats& stats = env.current_stats<StatsResetOverworld_Descriptor::Stats>();

    const Target target = TARGET;
    if (target != Target::STRONG_SPAWN){
        //  If one was already there when the player saved, it is the same one after every start.
        if (wait_for_battle(env, context, [](ProControllerContext& context){
            pbf_wait(context, 6000ms);
        })){
            env.log("The one of the saved game attacks. Running from it to get a new one.");
            run_away(env.console, context, 10s);
        }
    }

    const size_t tries =
        target == Target::ARTICUNO ? TRIES_ARTICUNO :
        target == Target::ZAPDOS ? TRIES_ZAPDOS :
        target == Target::STRONG_SPAWN ? 1 :
        TRIES_OTHERS;
    for (size_t c = 1; c <= tries; c++){
        env.log("Looking for it: " + std::to_string(c) + " of " + std::to_string(tries));
        if (!meet(env, context)){
            env.log("No battle.", COLOR_ORANGE);
            continue;
        }
        stats.battles++;
        env.update_stats();
        if (is_right_pokemon(env, context)){
            return true;
        }
        if (c < tries){
            run_away(env.console, context, 10s);
        }
    }
    return false;
}

bool StatsResetOverworld::catch_pokemon(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context
){
    StatsResetOverworld_Descriptor::Stats& stats = env.current_stats<StatsResetOverworld_Descriptor::Stats>();

    const CatchResults result = basic_catcher(env.console, context, LANGUAGE, BALL_SELECT.slug(), 999);
    switch (result.result){
    case CatchResult::POKEMON_CAUGHT:
        stats.caught++;
        env.update_stats();
        break;
    case CatchResult::OUT_OF_BALLS:
        if (result.balls_used == 0 && stats.caught == 0){
            throw UserSetupError(env.console, "The ball that you chose in \"Ball Select\" is not in your bag.");
        }
        env.log("Out of balls.", COLOR_RED);
        return false;
    default:
        env.log("It was not caught.", COLOR_RED);
        return false;
    }

    context.wait_for_all_requests();
    env.log("Looking at it in the boxes.");
    menus_to_boxsystem(env.console, context);
    //  To the last place of the party.
    pbf_wait(context, 500ms);
    pbf_press_dpad(context, DPAD_LEFT, 80ms, 1000ms);
    pbf_press_dpad(context, DPAD_UP, 80ms, 1000ms);
    pbf_press_dpad(context, DPAD_UP, 80ms, 1000ms);
    change_view_to_judge(env.console, context, LANGUAGE);
    context.wait_for(500ms);

    //  The kind, below the name that the player can give.
    const std::set<std::string> names = read_name(env.console, LANGUAGE, BOX_KIND);
    if (!names.empty() && !names.contains(target_slug())){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "The last " + STRING_POKEMON + " of the party is not the right one, but: " + names_of(names) + ". You need exactly 5 in your party when you save.",
            env.console
        );
    }
    return true;
}


bool StatsResetOverworld::check_pokemon(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context
){
    StatsResetOverworld_Descriptor::Stats& stats = env.current_stats<StatsResetOverworld_Descriptor::Stats>();

    VideoSnapshot screen = env.console.video().snapshot();
    IvJudgeReaderScope reader(env.console, LANGUAGE);
    const IvJudgeReader::Results ivs = reader.read(env.console, screen);
    env.log("Judge: " + ivs.to_string());

    bool ok = true;
    ok &= HP.matches(stats.errors, ivs.hp);
    ok &= ATTACK.matches(stats.errors, ivs.attack);
    ok &= DEFENSE.matches(stats.errors, ivs.defense);
    ok &= SPATK.matches(stats.errors, ivs.spatk);
    ok &= SPDEF.matches(stats.errors, ivs.spdef);
    ok &= SPEED.matches(stats.errors, ivs.speed);
    ok &= box_nature_matches(env.console, env.console, screen, NATURE);
    env.update_stats();

    if (BoxShinySymbolDetector().detect(screen)){
        env.log("It is shiny!", COLOR_BLUE);
        return true;
    }

    const bool only_read = TARGET == Target::ONLY_READ;
    if ((ok && MARK != MarkFilter::ANYTHING) || only_read){
        const MarkResult mark = check_mark_from_box(env.console, context, LANGUAGE);
        if (mark.mark != Mark::NONE){
            stats.marks++;
            env.update_stats();
        }
        ok &= mark_filter_match(MARK, mark.mark);
    }
    return ok || only_read;
}



void StatsResetOverworld::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    StatsResetOverworld_Descriptor::Stats& stats = env.current_stats<StatsResetOverworld_Descriptor::Stats>();

    const bool only_read = TARGET == Target::ONLY_READ;
    if (MARK != MarkFilter::ANYTHING || only_read){
        prepare_mark_check(LANGUAGE);
    }

    if (START_LOCATION.start_in_grip_menu()){
        grip_menu_connect_go_home(context);
        if (only_read){
            resume_game_no_interact(
                env.console, context,
                ConsoleSettings::instance().TOLERATE_SYSTEM_UPDATE_MENU_FAST
            );
        }
    }else if (only_read){
        //  Not B, which leaves the boxes.
        require_player(env.console, context, BUTTON_LCLICK);
    }else{
        //  Connect the controller.
        require_player(env.console, context, BUTTON_B);
        ssf_press_button(context, BUTTON_HOME, GameSettings::instance().GAME_TO_HOME_DELAY_SAFE0, 160ms);
    }

    if (only_read){
        change_view_to_judge(env.console, context, LANGUAGE);
        context.wait_for(500ms);
        env.log("Read: " + names_of(read_name(env.console, LANGUAGE, BOX_KIND)));
        check_pokemon(env, context);
        send_program_finished_notification(
            env, NOTIFICATION_PROGRAM_FINISH,
            "Done. The log has what was read.",
            env.console.video().snapshot(), false
        );
        GO_HOME_WHEN_DONE.run_end_of_program(context);
        return;
    }

    const WallDuration PERIOD = std::chrono::hours(TIME_ROLLBACK_HOURS);
    WallClock last_touch = current_time();
    m_map_nudge = 0;

    const size_t max_failures = TARGET == Target::ZAPDOS ? MAX_FAILURES_ZAPDOS : MAX_FAILURES;
    size_t failures = 0;
    size_t failed_catches = 0;
    while (true){
        env.update_stats();
        if (TIME_ROLLBACK_HOURS > 0 && current_time() - last_touch >= PERIOD){
            rollback_hours_from_home(
                env.console, context,
                TIME_ROLLBACK_HOURS,
                ConsoleSettings::instance().SETTINGS_TO_HOME_DELAY0
            );
            last_touch += PERIOD;
        }
        reset_game_from_home_with_inference(
            env.console, context,
            ConsoleSettings::instance().TOLERATE_SYSTEM_UPDATE_MENU_FAST
        );
        stats.resets++;
        env.update_stats();

        bool caught = false;
        try{
            if (!find_pokemon(env, context)){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::NO_ERROR_REPORT,
                    "No battle with the right " + STRING_POKEMON + " started. Did you save in the right place?",
                    env.console
                );
            }
            caught = catch_pokemon(env, context);
            failures = 0;
            failed_catches = caught ? 0 : failed_catches + 1;
        }catch (OperationFailedException& e){
            stats.errors++;
            env.update_stats();
            failures++;
            if (failures >= max_failures){
                throw;
            }
            e.send_recoverable_error_notif_and_telemetry_report(env, NOTIFICATION_ERROR_RECOVERABLE);
        }

        if (failed_catches >= MAX_FAILED_CATCHES){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "It was not caught, " + std::to_string(failed_catches) + " battles in a row. Choose another ball, or have more of them.",
                env.console
            );
        }
        if (caught){
            //  An error in here stops the program: the Pokemon may be the right one.
            if (check_pokemon(env, context)){
                break;
            }
        }

        //  Add a little extra wait time since correctness matters here.
        ssf_press_button(context, BUTTON_HOME, GameSettings::instance().GAME_TO_HOME_DELAY_SAFE0, 160ms);
    }

    stats.matches++;
    env.update_stats();
    env.log("Result Found!", COLOR_BLUE);

    context.wait_for_all_requests();
    VideoSnapshot screen = env.console.video().snapshot();
    pbf_wait(context, 1000ms);
    pbf_press_button(context, BUTTON_CAPTURE, 2000ms, 5000ms);
    send_program_finished_notification(
        env, NOTIFICATION_PROGRAM_FINISH,
        "Found a match! Save the game to keep it.",
        screen, false
    );
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



}
}
}
