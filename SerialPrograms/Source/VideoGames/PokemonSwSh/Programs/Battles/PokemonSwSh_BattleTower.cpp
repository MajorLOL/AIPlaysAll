/*  PokemonSwSh Battle Tower
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What a win gives (2 BP at every rank), the ranks and how a team is sent back to
 *  the desk after Leon and at a new rank:
 *  https://bulbapedia.bulbagarden.net/wiki/Battle_Tower_(Galar)
 *  https://www.smogon.com/forums/threads/8th-generation-battle-tower-discussion-records.3656190/
 *
 */

#include <atomic>
#include <format>
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/NintendoSwitch_Settings.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_GameEntry.h"
#include "PokemonSwSh_BattleConsole.h"
#include "PokemonSwSh_BattleTower.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace Pokemon;
using namespace std::chrono_literals;


namespace{

constexpr size_t TEAM_SIZE = 3;
constexpr uint64_t BP_PER_WIN = 2;

}   //  namespace


BattleTower_Descriptor::BattleTower_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSwSh:BattleTower",
        STRING_POKEMON + " SwSh", "Battle Tower",
        "Programs/PokemonSwSh/BattleTower.html",
        "Play the Single Battles of the Battle Tower over and over, for BP, Mints and the other rewards. "
        "Against the computer, not online.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct BattleTower_Descriptor::Stats : public StatsTracker{
    Stats()
        : battles(m_stats["Battles"])
        , wins(m_stats["Wins"])
        , losses(m_stats["Losses"])
        , unclear(m_stats["Unclear"])
        , bp(m_stats["BP (at least)"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Battles");
        m_display_order.emplace_back("Wins");
        m_display_order.emplace_back("Losses");
        m_display_order.emplace_back("Unclear", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("BP (at least)");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& wins;
    std::atomic<uint64_t>& losses;
    std::atomic<uint64_t>& unclear;
    std::atomic<uint64_t>& bp;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> BattleTower_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


BattleTower::BattleTower()
    : PREPARATION(
        "<b>Before you start:</b><br>"
        "You need to be the Champion. Put three strong " + STRING_POKEMON + " first in your party, the one that starts on top. "
        "No two in your party may be of the same kind or hold the same item. The Tower sets those above level 50 to 50. "
        "Set the text speed to Fast and the battle effects to Off.<br>"
        "Stand right in front of the person at the left counter who starts the battles, not one of the two BP shops next to them, and look at them. "
        "When the game brings you back to that desk, after a loss, after Leon or at a new rank, the program goes in again.<br>"
        "Each win gives 2 BP, at every rank. Each new rank gives BP and other rewards once.<br>"
        "<font color=\"orange\">The questions at the desk and the choice of the three " + STRING_POKEMON + " were never seen on a real screen. "
        "If the program stops there, start the first battle yourself, and start the program in that battle.</font>"
    )
    , TEAM(
        "<b>Your team:</b><br>"
        "The opening move comes first, as often as you set. After it the attacks, the best one first. "
        "Leave moves that do no damage out of the attacks. Only one " + STRING_POKEMON + " per battle can Dynamax.",
        TEAM_SIZE
    )
    , BY_EFFECT(
        "<b>Look at how effective the moves are:</b><br>"
        "Prefer an attack that the game calls super effective, and leave the ones that have no effect or no PP. "
        "Without it your order is used. The words are only known in English: in another language your order is used too.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , BATTLES(
        "<b>Stop after this many battles:</b><br>0 = go on until you press Stop.",
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , LOSSES_IN_A_ROW(
        "<b>Stop after this many losses in a row:</b><br>0 = never.",
        LockMode::LOCK_WHILE_RUNNING,
        5
    )
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_OPTION(START_LOCATION);
    PA_ADD_STATIC(PREPARATION);
    PA_ADD_OPTION(TEAM);
    PA_ADD_OPTION(BY_EFFECT);
    PA_ADD_OPTION(BATTLES);
    PA_ADD_OPTION(LOSSES_IN_A_ROW);
    PA_ADD_OPTION(NOTIFICATIONS);
}


void BattleTower::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    BattleTower_Descriptor::Stats& stats = env.current_stats<BattleTower_Descriptor::Stats>();

    class Listener : public BattleListener{
    public:
        Listener(
            SingleSwitchProgramEnvironment& env, BattleTower_Descriptor::Stats& stats,
            EventNotificationOption& status, uint32_t battles, uint32_t losses_in_a_row
        )
            : m_env(env)
            , m_stats(stats)
            , m_status(status)
            , m_battles(battles)
            , m_losses_in_a_row(losses_in_a_row)
        {}

        virtual bool on_battle_end(BattleEnd end, bool) override{
            m_done++;
            m_stats.battles++;
            m_lost++;
            switch (end){
            case BattleEnd::WON:
                m_stats.wins++;
                m_stats.bp += BP_PER_WIN;
                m_lost = 0;
                break;
            case BattleEnd::LOST:
                m_stats.losses++;
                break;
            case BattleEnd::UNCLEAR:
                m_stats.unclear++;
                break;
            }
            m_env.update_stats();
            send_program_status_notification(m_env, m_status);
            if (m_losses_in_a_row > 0 && m_lost >= m_losses_in_a_row){
                m_env.log(std::format("Stopped: {} battles in a row without a win.", m_lost), COLOR_RED);
                return false;
            }
            return m_battles == 0 || m_done < m_battles;
        }

    private:
        SingleSwitchProgramEnvironment& m_env;
        BattleTower_Descriptor::Stats& m_stats;
        EventNotificationOption& m_status;
        const uint32_t m_battles;
        const uint32_t m_losses_in_a_row;
        uint32_t m_done = 0;
        uint32_t m_lost = 0;
    };

    if (START_LOCATION.start_in_grip_menu()){
        grip_menu_connect_go_home(context);
        resume_game_back_out(
            env.console, context,
            ConsoleSettings::instance().TOLERATE_SYSTEM_UPDATE_MENU_FAST,
            1600ms
        );
    }else{
        //  Connect the controller.
        require_player(env.console, context, BUTTON_B);
    }

    const BattlePlan plan{
        .team = TEAM.team(TEAM_SIZE),
        .read_moves = BY_EFFECT,
        .choose_team = true,
    };
    Listener listener(env, stats, NOTIFICATION_STATUS_UPDATE, BATTLES, LOSSES_IN_A_ROW);
    try{
        run_battles(env.console, context, plan, listener);
    }catch (OperationFailedException&){
        stats.errors++;
        env.update_stats();
        throw;
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}



}
}
}
