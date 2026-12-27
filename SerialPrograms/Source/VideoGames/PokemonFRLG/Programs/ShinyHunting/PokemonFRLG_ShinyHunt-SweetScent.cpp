/*  Shiny Hunt - Sweet Scent
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_DialogDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_PartyDialogs.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_PartyMemberMenuReader.h"
#include "AIPlaysAll/AIPlaysAll_ShinyClip.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Navigation.h"
#include "PokemonFRLG_ShinyHunt-SweetScent.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


ShinyHuntSweetScent_Descriptor::ShinyHuntSweetScent_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonFRLG:ShinyHuntSweetScent",
        Pokemon::STRING_POKEMON + " FRLG", "Shiny Hunt - Sweet Scent",
        "",
        "Shiny hunt without walking: Sweet Scent from the party, or turning in place in the grass (also in the Safari Zone).",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct ShinyHuntSweetScent_Descriptor::Stats : public StatsTracker{
    Stats()
        : encounters(m_stats["Encounters"])
        , shinies(m_stats["Shinies"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Encounters");
        m_display_order.emplace_back("Shinies");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& encounters;
    std::atomic<uint64_t>& shinies;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> ShinyHuntSweetScent_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


namespace{

//  Where the Sweet Scent user is in the party menu: "from_last" places up
//  from the last member (the option), or "from_top" places down from the
//  lead (found by looking).
struct SweetScentUser{
    bool from_top = false;
    int index = 0;
};

//  In the overworld: the party menu with the cursor on "user". True: the
//  member's menu (SUMMARY, field moves, SWITCH, ITEM, CANCEL) is open.
//  False: A opened no menu, so the cursor was past the last member (on
//  CANCEL); B is mashed back to the overworld.
bool open_member_menu(ConsoleHandle& console, ProControllerContext& context, const SweetScentUser& user){
    open_party_menu_from_overworld(console, context);
    for (int i = 0; i < (user.from_top ? user.index : 2 + user.index); i++){
        //  Down from the lead, or up: from the lead to CANCEL, then the last.
        pbf_move_left_joystick(context, {0, user.from_top ? -1.0 : +1.0}, 200ms, 300ms);
    }
    PartySelectionWatcher selected(COLOR_RED);
    context.wait_for_all_requests();
    int ret = run_until<ProControllerContext>(
        console, context,
        [](ProControllerContext& context){
            pbf_press_button(context, BUTTON_A, 200ms, 1800ms);
        },
        {selected}
    );
    if (ret < 0){
        pbf_mash_button(context, BUTTON_B, 3000ms);
        context.wait_for_all_requests();
        return false;
    }
    return true;
}

std::string describe(const SweetScentUser& user){
    return user.from_top
        ? "party slot " + std::to_string(user.index + 1) + " from the top"
        : std::to_string(user.index) + " places from the last of the party";
}

//  With the member's menu open: the row of SWEET SCENT in it (SUMMARY = 0),
//  0 if the menu was read and doesn't list it, -1 if it couldn't be read.
int sweet_scent_row(ConsoleHandle& console, ProControllerContext& context, const SweetScentUser& user){
    //  The window has opened; let it be drawn whole.
    pbf_wait(context, 300ms);
    context.wait_for_all_requests();
    const std::optional<PartyMemberMenu> menu =
        read_party_member_menu(console, Language::English, console.video().snapshot());
    if (!menu){
        console.log("Sweet Scent: the menu of " + describe(user) + " could not be read.", COLOR_ORANGE);
        return -1;
    }
    std::string moves;
    for (const std::string& move : menu->field_moves){
        moves += moves.empty() ? "" : ", ";
        moves += move.empty() ? "(not read)" : move;
    }
    console.log("Sweet Scent: the menu of " + describe(user) + " lists " + (moves.empty() ? "no field moves" : moves) + ".");
    const std::optional<size_t> row = menu->row_of("sweet-scent");
    return row ? (int)*row : 0;
}

//  AIPlaysAll: Sweet Scent from the overworld, checked. Pokemon
//  Automation's use_sweet_scent_from_overworld() presses A on the second
//  row of the member "from_last" places from the last without looking: on a
//  member without Sweet Scent that opens its SUMMARY or uses another field
//  move, and the hunt stops after 5 "battles" that never came (testlog
//  11 dec 2026: FROM_LAST 0 picked LAPRAS, the last of the party). This one
//  reads the member's menu and goes to its SWEET SCENT row; if the member
//  has none, it looks through the party from the top and keeps the member
//  it finds for the next times.
void use_sweet_scent_checked(ConsoleHandle& console, ProControllerContext& context, SweetScentUser& user, bool& found){
    for (uint16_t errors = 0; errors < 5; errors++){
        int row = -1;
        const bool opened = open_member_menu(console, context, user);
        if (opened){
            row = sweet_scent_row(console, context, user);
        }else if (found){
            console.log("Sweet Scent: the menu of " + describe(user) + " did not open.", COLOR_ORANGE);
            continue;
        }
        if (row == 0 || !opened){
            //  Not this member (or no member there): look through the party.
            if (opened){
                pbf_mash_button(context, BUTTON_B, 3000ms);
                context.wait_for_all_requests();
            }
            console.log("Sweet Scent: not in the menu of " + describe(user) + ". Looking through the party.", COLOR_ORANGE);
            row = 0;
            for (int slot = 0; slot < 6; slot++){
                SweetScentUser look{true, slot};
                if (!open_member_menu(console, context, look)){
                    break;  //  past the last member
                }
                const int look_row = sweet_scent_row(console, context, look);
                if (look_row > 0){
                    user = look;
                    row = look_row;
                    break;
                }
                pbf_mash_button(context, BUTTON_B, 3000ms);
                context.wait_for_all_requests();
            }
            if (row <= 0){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "No Pokémon in the party knows Sweet Scent (no SWEET SCENT in any party menu). It is no TM "
                    "or HM: the Bulbasaur, Oddish and Bellsprout families learn it by level, and the Move "
                    "Maniac on Two Island teaches it again for a Big Mushroom or two Tiny Mushrooms. Or "
                    "choose \"Turn in place\": that needs no move.",
                    console
                );
            }
            found = false;
        }
        if (row < 0){
            //  Not read (another language, or a picture between two frames):
            //  the old way, the second row.
            row = 1;
        }
        for (int i = 0; i < row; i++){
            pbf_move_left_joystick(context, {0, -1}, 200ms, 300ms);
        }
        pbf_press_button(context, BUTTON_A, 200ms, 1800ms);
        pbf_press_button(context, BUTTON_A, 200ms, 800ms);
        context.wait_for_all_requests();
        if (!found){
            found = true;
            console.log("Sweet Scent: used by the member at " + describe(user) + ".", COLOR_BLUE);
        }
        console.log("Used Sweet Scent.");
        return;
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "Failed to open the menu of the Sweet Scent user 5 times in a row.",
        console
    );
}

}


ShinyHuntSweetScent::ShinyHuntSweetScent()
    : HOW_TO(
        "<b>Before you start:</b> text speed Fast and the game's sound on (a shiny is heard). Stand in the grass "
        "(or in a cave) where the Pokémon you want appears, with a lead that can always run: one with a Smoke Ball "
        "or the ability Run Away. Being faster than the wild ones works too, but not against Diglett, Dugtrio and "
        "Wobbuffet: they can stop you from running, and then the program has to fight with the first move of the "
        "lead. For Sweet Scent, a Pokémon in the party must know it: the program finds it "
        "in the party by itself and stops with a message if no one knows it. For turning in place, stand in the grass or a cave, facing the way the "
        "choice below says (up or down, or left or right). Don't stand on the tile of an exit or right above or below "
        "a sign: turning towards it leaves the cave or opens the sign. Turning takes no steps, so it works in the "
        "Safari Zone too.<br><br>"
        "Experimental: not tried on a Switch yet."
    )
    , METHOD(
        "<b>How to start a battle:</b>",
        {
            {Method::SWEET_SCENT,       "sweet-scent",  "Sweet Scent from the party"},
            {Method::SPIN_LEFT_RIGHT,   "spin-lr",      "Turn in place (stand facing up or down)"},
            {Method::SPIN_UP_DOWN,      "spin-ud",      "Turn in place (stand facing left or right)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Method::SWEET_SCENT
    )
    , FROM_LAST(
        "<b>Sweet Scent user:</b><br>Where to look first: how many places from the last of the party (0 = the last). "
        "If that one doesn't know it, the program looks through the party itself.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 5
    )
    , GO_HOME_WHEN_DONE(true)
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATION_SHINY("Shiny found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_SHINY,
        &NOTIFICATION_PROGRAM_FINISH,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(METHOD);
    PA_ADD_OPTION(FROM_LAST);
    PA_ADD_OPTION(SPECIES_TALLY);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}


void ShinyHuntSweetScent::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    ShinyHuntSweetScent_Descriptor::Stats& stats = env.current_stats<ShinyHuntSweetScent_Descriptor::Stats>();
    //  AIPlaysAll: enough pictures a second for the clip of a shiny.
    AIPlaysAll::ShinyClipScope shiny_clip(env.console);

    home_black_border_check(env.console, context);
    SPECIES_TALLY.reset();

    const Method method = METHOD;
    //  Swapped after every battle: the first turn must not be where the player faces.
    bool leftright = method == Method::SPIN_LEFT_RIGHT;
    uint16_t misses = 0;
    SweetScentUser sweet_scent_user{false, (int)FROM_LAST};
    bool sweet_scent_found = false;
    while (true){
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        //  -1: no battle, 0: a battle that is not shiny, 1: a shiny.
        int result = -1;
        if (method == Method::SWEET_SCENT){
            use_sweet_scent_checked(env.console, context, sweet_scent_user, sweet_scent_found);
            BlackScreenWatcher battle_entered(COLOR_RED);
            context.wait_for_all_requests();
            if (wait_until(env.console, context, 10000ms, {battle_entered}) == 0){
                result = handle_encounter(env.console, context, true) ? 1 : 0;
            }else{
                //  "Looks like there's nothing here": close it.
                pbf_mash_button(context, BUTTON_B, 2000ms);
            }
        }else{
            result = grass_spin(env.console, context, leftright);
            leftright = !leftright;
        }

        if (result < 0){
            stats.errors++;
            env.update_stats();
            if (++misses >= 5){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "No battle started 5 times in a row: is the player in the grass, and does the Pokémon know Sweet Scent?",
                    env.console
                );
            }
            continue;
        }
        misses = 0;

        if (result == 1){
            stats.shinies++;
            env.update_stats();
            //  AIPlaysAll: the species (read when the game language is set) in
            //  the message with the picture, then a clip of the last seconds.
            const std::string species = SPECIES_TALLY.count(env.console, true);
            AIPlaysAll::send_shiny_found(env, env.console, NOTIFICATION_SHINY, "ShinyHunt-SweetScent", species);
            break;
        }

        stats.encounters++;
        env.update_stats();
        SPECIES_TALLY.count(env.console, false);
        flee_battle(env.console, context);
        context.wait_for_all_requests();
    }

    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



}
}
}
