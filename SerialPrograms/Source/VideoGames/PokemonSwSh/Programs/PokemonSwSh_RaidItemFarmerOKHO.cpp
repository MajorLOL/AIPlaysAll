/*  OHKO Raid Farmer
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/PrettyPrint.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/StartupChecks/StartProgramChecks.h"
#include "NintendoSwitch/NintendoSwitch_Settings.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonSwSh/Commands/PokemonSwSh_Commands_GameEntry.h"
#include "VideoGames/PokemonSwSh/Commands/PokemonSwSh_Commands_DateSpam.h"
#include "VideoGames/PokemonSwSh/Inference/Dens/PokemonSwSh_RaidCatchDetector.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_GameEntry.h"
#include "VideoGames/PokemonSwSh/Programs/Hosting/PokemonSwSh_DenTools.h"
#include "PokemonSwSh_RaidItemFarmerOKHO.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace Pokemon;


RaidItemFarmerOHKO_Descriptor::RaidItemFarmerOHKO_Descriptor()
    : MultiSwitchProgramDescriptor(
        "PokemonSwSh:RaidItemFarmerOHKO",
        STRING_POKEMON + " SwSh", "Raid Item Farmer (OHKO)",
        "Programs/PokemonSwSh/RaidItemFarmerOHKO.html",
        "Farm items from raids that can be OHKO'ed. (requires multiple Switches)",
        PanelQualityStanding::OFFICIAL_BELOW_STANDARDS,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::NONE,
        AllowCommandsWhenRunning::DISABLE_COMMANDS,
        2, 4, 2
    )
{}



RaidItemFarmerOHKO_Console::RaidItemFarmerOHKO_Console(std::string label, bool host)
    : GroupOption(std::move(label), LockMode::LOCK_WHILE_RUNNING)
    , m_host(host)
    , HOST_LABEL("This Switch hosts the raids. It closes the game before the end of each raid to keep the den, so it can't catch anything.")
    , MOVE_SLOT(
        "<b>Move Slot:</b><br>Attack with this move. (1 is the top one)<br>"
        "For the other moves the battle menu must be open when the program attacks. "
        "If it picks the wrong thing, increase the \"Raid Start to Attack Delay\".",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 4
    )
    , CATCH(
        "<b>Catch:</b><br>Catch the " + STRING_POKEMON + " with the ball that the game shows first.<br>"
        "You need enough of that ball and room in your boxes. In the options of the game, "
        "set Send to Boxes to Automatic and Give Nicknames to Don't Give.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
{
    if (host){
        PA_ADD_STATIC(HOST_LABEL);
    }
    PA_ADD_OPTION(MOVE_SLOT);
    if (!host){
        PA_ADD_OPTION(CATCH);
    }
}


RaidItemFarmerOHKO::RaidItemFarmerOHKO()
    : BACKUP_SAVE(
        "<b>Load Backup Save:</b><br>For backup save soft-locking method.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , CONSOLE0("Switch 0 (Top Left)", true)
    , CONSOLE1("Switch 1 (Top Right)", false)
    , CONSOLE2("Switch 2 (Bottom Left)", false)
    , CONSOLE3("Switch 3 (Bottom Right)", false)
//    , m_advanced_options(
//        "<font size=4><b>Advanced Options:</b> You should not need to touch anything below here.</font>"
//    )
    , WAIT_FOR_STAMP_DELAY0(
        "<b>Wait for Stamp Delay:</b><br>Wait this long for the stamp to show up.",
        LockMode::LOCK_WHILE_RUNNING,
        "3000 ms"
    )
    , ENTER_STAMP_MASH_DURATION0(
        "<b>Enter Stamp Mash Duration:</b><br>Mash A this long to enter a raid from its stamp.",
        LockMode::LOCK_WHILE_RUNNING,
        "5000 ms"
    )
    , RAID_START_MASH_DURATION0(
        "<b>Raid Start Mash Duration:</b><br>Mash A this long to start raid.",
        LockMode::LOCK_WHILE_RUNNING,
        "10 s"
    )
    , RAID_START_TO_ATTACK_DELAY0(
        "<b>Raid Start to Attack Delay:</b><br>Time from start raid to when the raiders attack.<br>"
        "Do not over-optimize this timing unless you are running with 4 Switches. The Wishiwashi NPC will break the program.",
        LockMode::LOCK_WHILE_RUNNING,
        "30 s"
    )
    , ATTACK_TO_CATCH_DELAY0(
        "<b>Attack to Catch Delay:</b><br>Time from when you attack to when the catch selection appears.<br>"
        "Do not over-optimize this timing unless you are running with 4 Switches. The Clefairy NPC's Follow Me will break the program.",
        LockMode::LOCK_WHILE_RUNNING,
        "18 s"
    )
    , RETURN_TO_OVERWORLD_DELAY0(
        "<b>Return to Overworld Delay:</b><br>Time from when you don't catch to when you return to the overworld.",
        LockMode::LOCK_WHILE_RUNNING,
        "18 s"
    )
    , CATCH_TO_OVERWORLD_DELAY0(
        "<b>Catch to Overworld Delay:</b><br>Time from when you throw the ball to when you return to the overworld. This is only for a Switch that catches.",
        LockMode::LOCK_WHILE_RUNNING,
        "45 s"
    )
    , TOUCH_DATE_INTERVAL0(
        "<b>Rollover Prevention:</b><br>Prevent the den from rolling over by periodically touching the date. If set to zero, this feature is disabled.",
        LockMode::LOCK_WHILE_RUNNING,
        "4 hours"
    )
{
    PA_ADD_OPTION(BACKUP_SAVE);
    PA_ADD_OPTION(CONSOLE0);
    PA_ADD_OPTION(CONSOLE1);
    PA_ADD_OPTION(CONSOLE2);
    PA_ADD_OPTION(CONSOLE3);
//    PA_ADD_STATIC(m_advanced_options);
    PA_ADD_OPTION(WAIT_FOR_STAMP_DELAY0);
    PA_ADD_OPTION(ENTER_STAMP_MASH_DURATION0);
    PA_ADD_OPTION(RAID_START_MASH_DURATION0);
    PA_ADD_OPTION(RAID_START_TO_ATTACK_DELAY0);
    PA_ADD_OPTION(ATTACK_TO_CATCH_DELAY0);
    PA_ADD_OPTION(RETURN_TO_OVERWORLD_DELAY0);
    PA_ADD_OPTION(CATCH_TO_OVERWORLD_DELAY0);
    PA_ADD_OPTION(TOUCH_DATE_INTERVAL0);

    RaidItemFarmerOHKO::update_active_consoles(2);
}

const RaidItemFarmerOHKO_Console& RaidItemFarmerOHKO::console_options(size_t index) const{
    switch (index){
    case 0:  return CONSOLE0;
    case 1:  return CONSOLE1;
    case 2:  return CONSOLE2;
    default: return CONSOLE3;
    }
}
void RaidItemFarmerOHKO::update_active_consoles(size_t switch_count){
    CONSOLE2.set_visibility(switch_count > 2 ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    CONSOLE3.set_visibility(switch_count > 3 ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
}


//  Attack with a move. This always takes 5 seconds.
void attack_in_raid(ProControllerContext& context, uint8_t move_slot){
    Milliseconds mash_duration = 5000ms;
    if (move_slot > 1){
        //  Go into the moves, out and in again. So this still gets there if the
        //  menu isn't open yet at the first button.
        pbf_press_button(context, BUTTON_A, 160ms, 640ms);
        pbf_press_button(context, BUTTON_B, 160ms, 640ms);
        pbf_press_button(context, BUTTON_A, 160ms, 640ms);
        mash_duration -= 2400ms;
        for (uint8_t c = 1; c < move_slot; c++){
            pbf_press_dpad(context, DPAD_DOWN, 160ms, 240ms);
            mash_duration -= 400ms;
        }
    }
    pbf_mash_button(context, BUTTON_A, mash_duration);
}

//  Without a picture, this waits as long as it does for a Switch that doesn't
//  catch. With a picture, it goes on as soon as the menu shows up.
void RaidItemFarmerOHKO::wait_for_catch_menu(ConsoleHandle& console, ProControllerContext& context) const{
    if (!console.video().snapshot()){
        pbf_wait(context, ATTACK_TO_CATCH_DELAY0);
        return;
    }
    context.wait_for_all_requests();
    RaidCatchWatcher detector(console.overlay());
    int ret = wait_until(
        console, context,
        ATTACK_TO_CATCH_DELAY0.get() + 10s,
        {detector}
    );
    if (ret == 0){
        console.log("Detected catch menu.");
        context.wait_for(250ms);
    }else{
        console.log("Unable to find the catch menu. Going on without it.", COLOR_RED);
    }
}

void RaidItemFarmerOHKO::program(MultiSwitchProgramEnvironment& env, CancellableScope& scope){
    ProControllerContext host(scope, env.console(0).controller<ProController>());
    size_t switches = env.consoles();

    WallDuration TOUCH_DATE_INTERVAL = TOUCH_DATE_INTERVAL0;

    env.run_in_parallel<ProController>(
        scope,
        [](ConsoleHandle& console, ProControllerContext& context){
            StartProgramChecks::check_performance_class_wired_or_wireless(context);
            grip_menu_connect_go_home(context);
        }
    );

    WallClock last_touch = current_time();
    if (TOUCH_DATE_INTERVAL > 0ms){
        touch_date_from_home(env.console(0), host, ConsoleSettings::instance().SETTINGS_TO_HOME_DELAY0);
        last_touch = current_time();
    }
    env.run_in_parallel<ProController>(
        scope,
        [](ConsoleHandle& console, ProControllerContext& context){
            if (console.index() == 0){
                resume_game_front_of_den_nowatts(context, ConsoleSettings::instance().TOLERATE_SYSTEM_UPDATE_MENU_SLOW);
            }else{
                resume_game_no_interact(console, context, ConsoleSettings::instance().TOLERATE_SYSTEM_UPDATE_MENU_SLOW);
            }
        }
    );


    for (uint32_t raids = 0;; raids++){
        env.log("Raids Completed: " + tostr_u_commas(raids));

        host.wait_for_all_requests();
        env.run_in_parallel<ProController>(
            scope,
            [&](ConsoleHandle& console, ProControllerContext& context){
                if (console.index() == 0){
                    enter_den(context, 0ms, false, false);
                }else{
                    pbf_press_button(context, BUTTON_Y, 80ms, GameSettings::instance().OPEN_YCOMM_DELAY0);
                    pbf_press_dpad(context, DPAD_UP, 40ms, 0ms);
                    pbf_move_right_joystick(context, {0, +1}, 40ms, 0ms);
                    pbf_press_button(context, BUTTON_X, 80ms, 80ms);
                }
            }
        );

        enter_lobby(host, 0ms, false, Catchability::ALWAYS_CATCHABLE);

        host.wait_for_all_requests();
        env.run_in_parallel<ProController>(
            scope, 1, switches,
            [&](ConsoleHandle& console, ProControllerContext& context){
                pbf_wait(context, WAIT_FOR_STAMP_DELAY0);
                pbf_press_button(context, BUTTON_X, 80ms, 80ms);
                pbf_press_dpad(context, DPAD_RIGHT, 80ms, 80ms);
                pbf_mash_button(context, BUTTON_A, ENTER_STAMP_MASH_DURATION0);
            }
        );

        //  Start Raid
        pbf_press_dpad(host, DPAD_UP, 40ms, 360ms);

        host.wait_for_all_requests();
        env.run_in_parallel<ProController>(
            scope,
            [&](ConsoleHandle& console, ProControllerContext& context){
                pbf_mash_button(context, BUTTON_A, RAID_START_MASH_DURATION0);
                pbf_wait(context, RAID_START_TO_ATTACK_DELAY0);

                const RaidItemFarmerOHKO_Console& options = console_options(console.index());
                attack_in_raid(context, options.MOVE_SLOT);

                if (options.catches()){
                    wait_for_catch_menu(console, context);
                    pbf_press_button(context, BUTTON_A, 160ms, 1840ms);     //  Catch
                    pbf_mash_button(context, BUTTON_A, 1000ms);             //  Throw the ball
                    pbf_mash_button(context, BUTTON_B, CATCH_TO_OVERWORLD_DELAY0);
                    return;
                }

                pbf_wait(context, ATTACK_TO_CATCH_DELAY0);

                if (console.index() == 0){
                    //  Add a little extra wait time since correctness matters here.
                    ssf_press_button(context, BUTTON_HOME, GameSettings::instance().GAME_TO_HOME_DELAY_SAFE0, 80ms);

                    close_game_from_home(console, context);

                    //  Touch the date.
                    if (TOUCH_DATE_INTERVAL > 0ms && current_time() - last_touch >= TOUCH_DATE_INTERVAL){
                        touch_date_from_home(console, context, ConsoleSettings::instance().SETTINGS_TO_HOME_DELAY0);
                        last_touch += TOUCH_DATE_INTERVAL;
                    }
                    start_game_from_home_with_inference(
                        console, context,
                        ConsoleSettings::instance().TOLERATE_SYSTEM_UPDATE_MENU_SLOW,
                        0, 0,
                        BACKUP_SAVE
                    );
                }else{
                    pbf_press_dpad(context, DPAD_DOWN, 80ms, 80ms);
                    Milliseconds delay = RETURN_TO_OVERWORLD_DELAY0;
                    if (delay > 5000ms){
                        pbf_mash_button(context, BUTTON_A, delay - 5000ms);
                        pbf_mash_button(context, BUTTON_B, 5000ms);
                    }else{
                        pbf_mash_button(context, BUTTON_A, delay);
                    }
                }
            }
        );


    }

}



}
}
}
