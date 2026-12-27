/*  Stats Reset
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/NintendoSwitch_Settings.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonSwSh/PokemonSwSh_Settings.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_BoxNatureDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_IvJudgeReader.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_SelectionArrowFinder.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_YCommDetector.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_GameEntry.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_BoxHelpers.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_MenuNavigation.h"
#include "PokemonSwSh_StatsReset.h"
#include "PokemonSwSh_StatsResetCheck.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


StatsReset_Descriptor::StatsReset_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSwSh:StatsReset",
        STRING_POKEMON + " SwSh", "Stats Reset",
        "Programs/PokemonSwSh/StatsReset.html",
        "Repeatedly receive gift " + STRING_POKEMON + " until you get the stats you want.",
        PanelQualityStanding::OFFICIAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
struct StatsReset_Descriptor::Stats : public StatsTracker{
    Stats()
        : attempts(m_stats["Attempts"])
        , errors(m_stats["Errors"])
        , matches(m_stats["Matches"])
    {
        m_display_order.emplace_back(Stat("Attempts"));
        m_display_order.emplace_back(Stat("Errors"));
        m_display_order.emplace_back(Stat("Matches"));
    }

    std::atomic<uint64_t>& attempts;
    std::atomic<uint64_t>& errors;
    std::atomic<uint64_t>& matches;
};
std::unique_ptr<StatsTracker> StatsReset_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}



StatsReset::StatsReset()
    : GO_HOME_WHEN_DONE(false)
    , LANGUAGE(
        "<b>Game Language:</b>",
        IV_READER().languages(),
        LockMode::LOCK_WHILE_RUNNING
    )
    , POKEMON(
        "<b>Gift " + STRING_POKEMON + ":</b>",
        {
            {GiftPokemon::TypeNull, "type-null",    "Type: Null"},
            {GiftPokemon::Cosmog,   "cosmog",       "Cosmog"},
            {GiftPokemon::Poipole,  "poipole",      "Poipole"},
            {GiftPokemon::Kubfu,    "kubfu",        "Kubfu"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        GiftPokemon::TypeNull
    )
    , m_about_kubfu(
        "<b>Kubfu:</b><br>"
        "Save in front of Mustard when he has the secret armor for you, after his three trials: talking to him then starts the scene with Kubfu.<br>"
        "Have 6 " + STRING_POKEMON + " in your party and nothing in the first place of the box that opens. The boxes must show the judge.<br>"
        "In the options of the game: Text Speed on Fast, Give Nicknames on Don't give, Send to Boxes on Automatic, Autosave off: the game would save a wrong one.<br>"
        "Kubfu can't be shiny. Not tested on a console yet."
    )
    , HP("<b>HP:</b>")
    , ATTACK("<b>Attack:</b>", IvJudgeFilter::NoGood)
    , DEFENSE("<b>Defense:</b>")
    , SPATK("<b>Sp. Atk:</b>")
    , SPDEF("<b>Sp. Def:</b>")
    , SPEED("<b>Speed:</b>")
    , NATURE(
        "<b>Nature:</b><br>Only stop at this nature. The five natures that change no stat look the same to the program.",
        NatureCheckerFilter_Database(),
        LockMode::LOCK_WHILE_RUNNING,
        NatureCheckerFilter::Any
    )
    , NOTIFICATION_PROGRAM_FINISH("Program Finished", true, true, ImageAttachmentMode::JPG)
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_OPTION(START_LOCATION);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);

    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(POKEMON);
    PA_ADD_STATIC(m_about_kubfu);
    PA_ADD_OPTION(HP);
    PA_ADD_OPTION(ATTACK);
    PA_ADD_OPTION(DEFENSE);
    PA_ADD_OPTION(SPATK);
    PA_ADD_OPTION(SPDEF);
    PA_ADD_OPTION(SPEED);
    PA_ADD_OPTION(NATURE);

    PA_ADD_OPTION(NOTIFICATIONS);

    StatsReset::on_config_value_changed(this);
    POKEMON.add_listener(*this);
}
StatsReset::~StatsReset(){
    POKEMON.remove_listener(*this);
}
void StatsReset::on_config_value_changed(void* object){
    m_about_kubfu.set_visibility(
        POKEMON == GiftPokemon::Kubfu ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN
    );
}


bool StatsReset::receive_kubfu(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    //  A long scene with black screens in it. B goes on with the text and never starts it
    //  again. Where the game asks something, the answer is A.
    pbf_mash_button(context, BUTTON_A, 5000ms);

    const WallClock deadline = current_time() + std::chrono::minutes(3);
    while (current_time() < deadline){
        context.wait_for_all_requests();
        SelectionArrowWatcher question(env.console.overlay(), {0.40, 0.45, 0.40, 0.35});
        YCommIconWatcher overworld;
        int ret = run_until<ProControllerContext>(
            env.console, context,
            [](ProControllerContext& context){
                pbf_mash_button(context, BUTTON_B, 30s);
            },
            {question, overworld}
        );
        if (ret == 0){
            pbf_press_button(context, BUTTON_A, 160ms, 1000ms);
            continue;
        }
        if (ret == 1){
            //  Not for a moment between two parts of the scene.
            context.wait_for(2000ms);
            if (YCommIconDetector(COLOR_RED, true).detect(env.console.video().snapshot())){
                return true;
            }
        }
    }
    return false;
}

bool StatsReset::find_kubfu_in_box(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    menus_to_boxsystem(env.console, context);
    context.wait_for(1000ms);
    for (size_t attempts = 0; attempts < 4; attempts++){
        const std::set<std::string> names = read_pokemon_name(env.console, context, LANGUAGE, BOX_POKEMON_KIND());
        if (names.contains("kubfu")){
            change_view_to_judge(env.console, context, LANGUAGE);
            context.wait_for(500ms);
            return true;
        }
        if (!names.empty()){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "The first place of the box does not have Kubfu, but: " + names_to_string(names) + ". "
                "Save with 6 " + STRING_POKEMON + " in your party and nothing in the first place of that box.",
                env.console
            );
        }
        //  The boxes can show less than this.
        pbf_press_button(context, BUTTON_PLUS, 160ms, 1840ms);
    }
    return false;
}



void StatsReset::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    if (START_LOCATION.start_in_grip_menu()){
        grip_menu_connect_go_home(context);
        resume_game_back_out(
            env.console,
            context,
            ConsoleSettings::instance().TOLERATE_SYSTEM_UPDATE_MENU_FAST,
            1600ms
        );
    }else{
        //  Connect the controller.
        require_player(env.console, context, BUTTON_B);
    }

    StatsReset_Descriptor::Stats& stats = env.current_stats<StatsReset_Descriptor::Stats>();

    const bool KUBFU = POKEMON == GiftPokemon::Kubfu;
    size_t kubfu_failures = 0;
    bool sure = true;

    VideoSnapshot screen;
    while (true){
        env.update_stats();

        context.wait_for_all_requests();
        if (KUBFU){
            bool has_kubfu = false;
            if (receive_kubfu(env, context)){
                env.log("The scene with Kubfu is over.", COLOR_PURPLE);
                pbf_mash_button(context, BUTTON_B, 1000ms);
                has_kubfu = find_kubfu_in_box(env, context);
            }else{
                env.log("The scene with Kubfu did not end.", COLOR_RED);
            }
            stats.attempts++;

            //  An error in the boxes stops the program: Kubfu is still there then.
            if (has_kubfu){
                kubfu_failures = 0;
                const StatsMatch match = check_stats_in_box(
                    env.console, context, LANGUAGE,
                    {HP, ATTACK, DEFENSE, SPATK, SPDEF, SPEED, NATURE},
                    stats.errors, screen
                );
                if (match != StatsMatch::NO){
                    sure = match == StatsMatch::YES;
                    break;
                }
            }else{
                stats.errors++;
                if (++kubfu_failures >= 3){
                    OperationFailedExceptionWithScreenshot::fire(
                        ErrorReportMode::NO_ERROR_REPORT,
                        "No Kubfu, 3 times in a row. Did you save in front of Mustard when he has the secret armor for you, "
                        "with 6 " + STRING_POKEMON + " in your party?",
                        env.console
                    );
                }
            }
        }else{
            BlackScreenOverWatcher detector;
            int result = run_until<ProControllerContext>(
                env.console, context,
                [this](ProControllerContext& context){
                    if (POKEMON == GiftPokemon::TypeNull){
                        pbf_mash_button(context, BUTTON_A, 10s);
                    }else{
                        pbf_mash_button(context, BUTTON_A, 5s);
                    }
                    pbf_mash_button(context, BUTTON_B, 20s);
                },
                {{detector}}
            );
            if (result == 0){
                env.log(STRING_POKEMON + " receive menu detected.", COLOR_PURPLE);
            }else{
                env.log(STRING_POKEMON + " receive menu timed out.", COLOR_RED);
            }
            stats.attempts++;

            pbf_mash_button(context, BUTTON_B, 1000ms);

            ssf_press_button(context, BUTTON_X, GameSettings::instance().OVERWORLD_TO_MENU_DELAY0, 160ms);
            box_scroll(context, DPAD_RIGHT);
            ssf_press_button(context, BUTTON_A, GameSettings::instance().MENU_TO_POKEMON_DELAY0, 160ms);
            ssf_press_button(context, BUTTON_R, GameSettings::instance().POKEMON_TO_BOX_DELAY0, 160ms);
            context.wait_for_all_requests();

            IvJudgeReaderScope reader(env.console, LANGUAGE);
            screen = env.console.video().snapshot();
            IvJudgeReader::Results results = reader.read(env.console, screen);
            bool ok = true;
            ok &= HP.matches(stats.errors, results.hp);
            ok &= ATTACK.matches(stats.errors, results.attack);
            ok &= DEFENSE.matches(stats.errors, results.defense);
            ok &= SPATK.matches(stats.errors, results.spatk);
            ok &= SPDEF.matches(stats.errors, results.spdef);
            ok &= SPEED.matches(stats.errors, results.speed);
            ok &= box_nature_matches(env.console, env.console, screen, NATURE);
            if (ok){
                break;
            }
        }

        //  Add a little extra wait time since correctness matters here.
        ssf_press_button(context, BUTTON_HOME, GameSettings::instance().GAME_TO_HOME_DELAY_SAFE0, 160ms);

        reset_game_from_home_with_inference(
            env.console, context,
            ConsoleSettings::instance().TOLERATE_SYSTEM_UPDATE_MENU_FAST
        );
    }

    stats.matches++;
    env.update_stats();
    env.log("Result Found!", COLOR_BLUE);

    pbf_wait(context, 5000ms);
    pbf_press_button(context, BUTTON_CAPTURE, 2000ms, 5000ms);

    send_program_finished_notification(
        env, NOTIFICATION_PROGRAM_FINISH,
        sure
            ? "Found a match!"
            : "Maybe a match: not everything could be read. Look for yourself.",
        screen, false
    );
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}


}
}
}
