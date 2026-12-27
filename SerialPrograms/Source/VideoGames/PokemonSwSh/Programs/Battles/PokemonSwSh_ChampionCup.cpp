/*  PokemonSwSh Champion Cup
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The tournament (three battles, as often as you like) and what it pays:
 *  https://bulbapedia.bulbagarden.net/wiki/Wyndon_Stadium/Champion_tournaments
 *  https://www.serebii.net/swordshield/championcuprematch.shtml
 *  https://lazy-game.com/pokemon-sword-shield/money.html
 *  https://www.famitsu.com/news/201912/12188553.html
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
#include "PokemonSwSh_ChampionCup.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace Pokemon;
using namespace std::chrono_literals;


namespace{

constexpr uint32_t BATTLES_PER_CUP = 3;

}   //  namespace


ChampionCup_Descriptor::ChampionCup_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSwSh:ChampionCup",
        STRING_POKEMON + " SwSh", "Champion Cup",
        "Programs/PokemonSwSh/ChampionCup.html",
        "Win the tournament of Wyndon Stadium over and over, for money. Only after the story.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct ChampionCup_Descriptor::Stats : public StatsTracker{
    Stats()
        : cups_won(m_stats["Cups Won"])
        , cups_lost(m_stats["Cups Lost"])
        , unclear(m_stats["Unclear"])
        , battles(m_stats["Battles"])
        , money(m_stats["Money (read)"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Cups Won");
        m_display_order.emplace_back("Cups Lost");
        m_display_order.emplace_back("Unclear", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Battles");
        m_display_order.emplace_back("Money (read)");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& cups_won;
    std::atomic<uint64_t>& cups_lost;
    std::atomic<uint64_t>& unclear;
    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& money;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> ChampionCup_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


ChampionCup::ChampionCup()
    : PREPARATION(
        "<b>Before you start:</b><br>"
        "You need to be the Champion. The trainers have " + STRING_POKEMON + " of level 60 to 80. Bring strong ones, best at level 100: "
        "then none of them wants to learn a new move. The first one of the party starts. Let it hold an Amulet Coin, which doubles the prize money.<br>"
        "Set the text speed to Fast, the battle effects to Off and the battle style to Set.<br>"
        "Stand right in front of the person at the desk in Wyndon Stadium, and look at them. "
        "The program takes the first answer to each question there. A cup is three battles.<br>"
        "<font color=\"orange\">The questions at the desk were never seen on a real screen. "
        "If the program stops there, start the first battle yourself, and start the program in that battle.</font>"
    )
    , EARNINGS(
        "<b>What it earns, by what guides say:</b><br>"
        "About 50,000 to 100,000 for a cup that you win, or 300,000 to 400,000 with a Gigantamax Meowth that uses G-Max Gold Rush three times in each battle. "
        "With four to six cups an hour (a guess) that is 0.2 to 0.6 million an hour, or 1.2 to 2.4 million with Meowth.<br>"
        "Watts bring more, but not by themselves: a Luxury Ball costs 100 W at a Watt Trader and sells for 1,500. "
        "\"Date Spam - Watt Farmer\" collects the Watts, you buy and sell the balls yourself."
    )
    , PARTY_SIZE(
        "<b>" + STRING_POKEMON + " in your party:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        6, 1, BATTLE_PARTY
    )
    , TEAM(
        "<b>Your party:</b><br>"
        "The opening move comes first, as often as you set. After it the attacks, the best one first. "
        "Leave moves that do no damage out of the attacks. Only one " + STRING_POKEMON + " per battle can Dynamax.",
        BATTLE_PARTY
    )
    , GOLD_RUSH(
        "<b>G-Max Gold Rush:</b><br>"
        "Whoever Dynamaxes uses only its 1st attack for those three turns, except when it has no effect. "
        "For a Gigantamax Meowth: put it first, with Pay Day or another Normal move as the 1st attack, and set Dynamax to \"At once\".",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , BY_EFFECT(
        "<b>Look at how effective the moves are:</b><br>"
        "Prefer an attack that the game calls super effective, and leave the ones that have no effect or no PP. "
        "Without it your order is used. The words are only known in English: in another language your order is used too.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , CUPS(
        "<b>Stop after this many cups:</b><br>0 = go on until you press Stop.",
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , LOST_IN_A_ROW(
        "<b>Stop after this many lost cups in a row:</b><br>0 = never.",
        LockMode::LOCK_WHILE_RUNNING,
        3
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
    PA_ADD_STATIC(EARNINGS);
    PA_ADD_OPTION(PARTY_SIZE);
    PA_ADD_OPTION(TEAM);
    PA_ADD_OPTION(GOLD_RUSH);
    PA_ADD_OPTION(BY_EFFECT);
    PA_ADD_OPTION(CUPS);
    PA_ADD_OPTION(LOST_IN_A_ROW);
    PA_ADD_OPTION(NOTIFICATIONS);
}


void ChampionCup::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    ChampionCup_Descriptor::Stats& stats = env.current_stats<ChampionCup_Descriptor::Stats>();

    class Listener : public BattleListener{
    public:
        Listener(
            SingleSwitchProgramEnvironment& env, ChampionCup_Descriptor::Stats& stats,
            EventNotificationOption& status, uint32_t cups, uint32_t lost_in_a_row
        )
            : m_env(env)
            , m_stats(stats)
            , m_status(status)
            , m_cups(cups)
            , m_lost_in_a_row(lost_in_a_row)
        {}

        virtual bool on_battle_end(BattleEnd end, bool) override{
            m_stats.battles++;
            switch (end){
            case BattleEnd::WON:
                m_round++;
                if (m_round >= BATTLES_PER_CUP){
                    cup_won();
                }
                break;
            case BattleEnd::LOST:
                m_stats.cups_lost++;
                cup_not_won();
                break;
            case BattleEnd::UNCLEAR:
                m_stats.unclear++;
                cup_not_won();
                break;
            }
            m_env.update_stats();
            return true;
        }
        //  Here and not after the last battle: the money of the cup comes in between.
        virtual bool on_desk(size_t battles) override{
            if (m_seen_desk && m_round > 0){
                //  Back after battles that were all won. One of them was not seen to end.
                cup_won();
                m_env.update_stats();
            }
            //  The first time the program can have started halfway through a cup.
            m_seen_desk = true;
            m_round = 0;
            if (battles == 0){
                return true;
            }
            send_program_status_notification(m_env, m_status);
            if (m_lost_in_a_row > 0 && m_lost >= m_lost_in_a_row){
                m_env.log(std::format("Stopped: {} cups in a row that were not won.", m_lost), COLOR_RED);
                return false;
            }
            return m_cups == 0 || m_done < m_cups;
        }
        virtual void on_money(uint32_t amount) override{
            m_stats.money += amount;
            m_env.update_stats();
        }

    private:
        void cup_won(){
            m_stats.cups_won++;
            m_done++;
            m_round = 0;
            m_lost = 0;
        }
        void cup_not_won(){
            m_done++;
            m_round = 0;
            m_lost++;
        }

    private:
        SingleSwitchProgramEnvironment& m_env;
        ChampionCup_Descriptor::Stats& m_stats;
        EventNotificationOption& m_status;
        const uint32_t m_cups;
        const uint32_t m_lost_in_a_row;
        bool m_seen_desk = false;
        uint32_t m_round = 0;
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
        .team = TEAM.team(PARTY_SIZE),
        .read_moves = BY_EFFECT,
        .read_money = true,
        .dynamax_first_attack = GOLD_RUSH,
        .gives_exp = true,
        .walk_to_desk = true,
    };
    Listener listener(env, stats, NOTIFICATION_STATUS_UPDATE, CUPS, LOST_IN_A_ROW);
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
