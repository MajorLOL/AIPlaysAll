/*  Mass Evolver
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "PokemonSV_CandyRoutines.h"
#include "PokemonSV_MassEvolve.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

using namespace Pokemon;


MassEvolve_Descriptor::MassEvolve_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSV:MassEvolve",
        STRING_POKEMON + " SV", "Mass Evolver",
        "",
        "Evolve a whole party or boxes of " + STRING_POKEMON + " with Rare Candy or Exp. Candy.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
struct MassEvolve_Descriptor::Stats : public StatsTracker{
    Stats()
        : m_boxes(m_stats["Boxes"])
        , m_evolved(m_stats["Evolved"])
        , m_not_evolved(m_stats["Not Evolved"])
        , m_errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Boxes", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Evolved");
        m_display_order.emplace_back("Not Evolved");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& m_boxes;
    std::atomic<uint64_t>& m_evolved;
    std::atomic<uint64_t>& m_not_evolved;
    std::atomic<uint64_t>& m_errors;
};
std::unique_ptr<StatsTracker> MassEvolve_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}



MassEvolve::~MassEvolve(){
    WHO.remove_listener(*this);
}
MassEvolve::MassEvolve()
    : INSTRUCTIONS(
        "Set \"Skip Move Learning\" to On in the options of the game, and save the game. "
        "Then open the bag from the main menu, put the cursor on the candy and start the program.<br>"
        "A " + STRING_POKEMON + " that needs something else to evolve (an item, a trade, friendship, a move, the time of the day) only gains the levels. "
        "The same goes for one that holds an Everstone. Nothing is released."
    )
    , INSTRUCTIONS_BOXES(
        "<b>Boxes:</b> Keep one " + STRING_POKEMON + " in your party. It stays there and gets no candies. "
        "The box that you opened last is the first one that is done. Fill its columns from the top."
    )
    , GO_HOME_WHEN_DONE(false)
    , WHO(
        "<b>" + STRING_POKEMON + " to Evolve:</b>",
        {
            {Who::PARTY,    "party",    "The party"},
            {Who::BOXES,    "boxes",    "Boxes, one column after the other"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Who::PARTY
    )
    , PARTY_COUNT(
        "<b>Number of Party " + STRING_POKEMON + ":</b><br>From the first one down.",
        LockMode::LOCK_WHILE_RUNNING,
        6, 1, 6
    )
    , BOXES(
        "<b>Number of Boxes:</b><br>Starting with the box that you opened last and continuing to the right.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 32
    )
    , CANDIES(
        "<b>Candies per " + STRING_POKEMON + ":</b><br>All at once. One Rare Candy is one level.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 100
    )
    , ROUNDS(
        "<b>Rounds:</b><br>Give the candies this many times to each " + STRING_POKEMON + ". "
        "It evolves once per round at most, so use 2 for one that evolves twice.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 5
    )
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_OPTION(INSTRUCTIONS);
    PA_ADD_OPTION(WHO);
    PA_ADD_OPTION(INSTRUCTIONS_BOXES);
    PA_ADD_OPTION(PARTY_COUNT);
    PA_ADD_OPTION(BOXES);
    PA_ADD_OPTION(CANDIES);
    PA_ADD_OPTION(ROUNDS);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);

    MassEvolve::on_config_value_changed(this);
    WHO.add_listener(*this);
}
void MassEvolve::on_config_value_changed(void* object){
    const bool boxes = WHO == Who::BOXES;
    const ConfigOptionState for_boxes = boxes ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN;
    const ConfigOptionState for_party = boxes ? ConfigOptionState::HIDDEN : ConfigOptionState::ENABLED;

    INSTRUCTIONS_BOXES.set_visibility(for_boxes);
    BOXES.set_visibility(for_boxes);
    PARTY_COUNT.set_visibility(for_party);
}



bool MassEvolve::evolve_slots(SingleSwitchProgramEnvironment& env, CandyUser& candies, size_t first, size_t count){
    MassEvolve_Descriptor::Stats& stats = env.current_stats<MassEvolve_Descriptor::Stats>();
    for (size_t slot = first; slot < first + count; slot++){
        bool evolved = false;
        bool candies_left = true;
        for (uint8_t round = 0; round < ROUNDS; round++){
            const CandyUser::Result result = candies.use(slot, CANDIES);
            if (!result.used){
                candies_left = false;
                break;
            }
            if (result.evolved){
                evolved = true;
                stats.m_evolved++;
                env.update_stats();
            }
        }
        //  Without any candy it had no chance.
        if (!evolved && candies_left){
            stats.m_not_evolved++;
            env.update_stats();
        }
        if (!candies_left){
            return false;
        }
    }
    return true;
}


void MassEvolve::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    assert_16_9_720p_min(env.logger(), env.console);
    MassEvolve_Descriptor::Stats& stats = env.current_stats<MassEvolve_Descriptor::Stats>();

    //  Connect the controller. This does nothing in the bag.
    require_player(env.console, context, BUTTON_LCLICK);

    bool candies_left = true;
    try{
        CandyUser candies(env.program_info(), env.console, context);
        candies.remember_candy();

        if (WHO == Who::PARTY){
            const size_t party = candies.open_party();
            env.log("The party has " + std::to_string(party) + " " + STRING_POKEMON + ".");
            candies_left = evolve_slots(env, candies, 0, std::min<size_t>(party, PARTY_COUNT));
        }else{
            candies.leave_bag();
            for_each_box_column(
                env, env.console, context, NOTIFICATION_ERROR_RECOVERABLE, BOXES,
                [&](uint8_t, uint8_t, uint8_t count){
                    send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);
                    candies_left = candies.enter_bag((size_t)count + 1);
                    if (candies_left){
                        candies_left = evolve_slots(env, candies, 1, count);
                    }
                    candies.leave_bag();
                    return candies_left;
                },
                [&]{
                    stats.m_boxes++;
                    env.update_stats();
                }
            );
        }
    }catch (OperationFailedException&){
        stats.m_errors++;
        env.update_stats();
        throw;
    }

    env.update_stats();
    if (!candies_left){
        env.log("Stopped: the candies are used up, or no longer recognized in the bag.", COLOR_ORANGE);
    }
    GO_HOME_WHEN_DONE.run_end_of_program(context);
    send_program_finished_notification(
        env, NOTIFICATION_PROGRAM_FINISH,
        candies_left ? "" : "The candies are used up, or no longer recognized in the bag."
    );
}


}
}
}
