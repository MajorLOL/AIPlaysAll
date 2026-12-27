/*  Enamorus Reset
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll/AIPlaysAll_LAMemory.h"
#include "VideoGames/PokemonLA/PokemonLA_Settings.h"
#include "VideoGames/PokemonLA/PokemonLA_TravelLocations.h"
#include "VideoGames/PokemonLA/Inference/Battles/PokemonLA_BattleMenuDetector.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_GameEntry.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_RegionNavigation.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_FlagNavigationAir.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_ShinyByPicture.h"
#include "PokemonLA_EnamorusReset.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{
    using namespace Pokemon;
    using namespace AIPlaysAll::LegendsArceus;

namespace{

constexpr uint16_t ENAMORUS = 905;
const char* const ADDRESS_FIELD = "Address of sys-botbase";

}


ResetVerdict verdict_of_battle(
    const std::vector<BoxPokemon>& wild, uint16_t species, const IvRange ivs[6]
){
    ResetVerdict verdict = ResetVerdict::WAIT;
    for (const BoxPokemon& pokemon : wild){
        if (pokemon.empty || pokemon.species != species){
            continue;
        }
        bool wanted = true;
        for (size_t c = 0; c < 6; c++){
            wanted &= ivs[c].min <= pokemon.ivs[c] && pokemon.ivs[c] <= ivs[c].max;
        }
        if (wanted){
            return ResetVerdict::KEEP;
        }
        verdict = ResetVerdict::RESET;
    }
    return verdict;
}



EnamorusReset_Descriptor::EnamorusReset_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonLA:EnamorusReset",
        STRING_POKEMON + " LA", "Enamorus Reset",
        "",
        "Travel to Enamorus again and again, for the IVs you want. You do the battle yourself.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::ENABLE_COMMANDS
    )
{}
class EnamorusReset_Descriptor::Stats : public StatsTracker{
public:
    Stats()
        : attempts(m_stats["Attempts"])
        , read(m_stats["IVs Read"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Attempts");
        m_display_order.emplace_back("IVs Read", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& attempts;
    std::atomic<uint64_t>& read;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> EnamorusReset_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


EnamorusReset::EnamorusReset()
    : HOW_TO(
        "<b>Experimental:</b> not tried on a console yet.<br>"
        "<b>What it does:</b> it travels from Jubilife Village to your flag at the Scarlet Bog (Crimson Mirelands), where "
        "Enamorus is, and tells you that it is your turn. When it is not the one you want, it restarts the game and goes "
        "there again. Hitting Enamorus and catching it is up to you, with your own controller or with the keyboard in this "
        "program.<br>"
        "<b>Before you start:</b> turn Autosave off in the settings of the game, put your flag at the Scarlet Bog, and save "
        "in front of the gate in Jubilife Village with your back to the gate. Do not save after that.<br>"
        "<b>What you can see:</b> the game never shows IVs, and the stats do not give them away. After the catch the effort "
        "level is all there is: 0 is an IV from 0 to 19, 1 is 20 to 25, 2 is 26 to 30 and 3 is 31. So level 0 in Attack and "
        "Speed (about 1 in 13) does not mean 0 IVs yet. To be sure of a 0, let Pokémon HOME judge it (Premium Plan) or read "
        "it from a modded Switch.<br>"
        "<b>The odds:</b> three of its six IVs are always 31. One stat with 0 is about 1 in 64, Attack and Speed both 0 about "
        "1 in 5120. With a modded Switch the Spawn Search shows how many times it still has to appear for that."
    )
    , DECISION(
        "<b>Your Decision:</b><br>Change this when the program waits for you.",
        {
            {ResetVerdict::WAIT,    "wait",     "Not decided yet"},
            {ResetVerdict::RESET,   "reset",    "Not this one: restart and go there again"},
            {ResetVerdict::KEEP,    "keep",     "This is the one: stop"},
        },
        LockMode::UNLOCK_WHILE_RUNNING,
        ResetVerdict::WAIT
    )
    , CHECK_BY(
        "<b>Who Decides:</b>",
        {
            {CheckBy::PLAYER,           "player",           "You, after the catch"},
            {CheckBy::MODDED_SWITCH,    "modded-switch",    "Modded Switch: the program, as soon as the battle starts"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        CheckBy::PLAYER
    )
    , IVS(
        false,
        "<b>Modded Switch: Wanted IVs:</b><br>HP, Atk, Def, SpA, SpD, Spe, each a number, a range such as 20-31, or x for any.",
        LockMode::LOCK_WHILE_RUNNING,
        "x 0 x x x 0", "x 0 x x x 0"
    )
    , SYSBOT_ADDRESS(
        false,
        "<b>Address of sys-botbase:</b><br>The IP address of the modded Switch, with the port if it is not 6000. Empty: "
        "the address that the setup asks for.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "192.168.1.90:6000"
    )
    , GO_TO_FLAG(
        "<b>Fly to the Flag:</b><br>Off: the program only travels to Bogbound Camp.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , STOP_DISTANCE(
        "<b>Stop Distance:</b><br>Get off when this close to the flag. Enamorus attacks when you come near.",
        LockMode::LOCK_WHILE_RUNNING,
        60, 10, 200
    )
    , NAVIGATION_TIMEOUT(
        "<b>Navigation Timeout:</b><br>Give up and reset if flag is not reached after this many seconds.",
        LockMode::LOCK_WHILE_RUNNING,
        180, 30
    )
    , NOTIFICATION_YOUR_TURN(
        "Your Turn",
        true, true, ImageAttachmentMode::JPG,
        {"Notifs"}
    )
    , NOTIFICATION_STATUS("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_YOUR_TURN,
        &NOTIFICATION_STATUS,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(DECISION);
    PA_ADD_OPTION(CHECK_BY);
    PA_ADD_OPTION(IVS);
    PA_ADD_OPTION(SYSBOT_ADDRESS);
    PA_ADD_OPTION(GO_TO_FLAG);
    PA_ADD_OPTION(STOP_DISTANCE);
    PA_ADD_OPTION(NAVIGATION_TIMEOUT);
    PA_ADD_OPTION(NOTIFICATIONS);
}


void EnamorusReset::travel(SingleSwitchProgramEnvironment& env, ProControllerContext& context, bool fresh_from_reset){
    goto_camp_from_jubilife(
        env, env.console, context,
        TravelLocations::instance().Mirelands_Bogbound, fresh_from_reset
    );
    if (GO_TO_FLAG){
        FlagNavigationAir session(
            env, env.console, context,
            STOP_DISTANCE, 0.5,
            std::chrono::seconds(NAVIGATION_TIMEOUT)
        );
        session.run_session();
        get_on_foot(env.console, context);
    }
    context.wait_for_all_requests();
}


ResetVerdict EnamorusReset::wait_for_verdict(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    const IvRange ivs[6]
){
    EnamorusReset_Descriptor::Stats& stats = env.current_stats<EnamorusReset_Descriptor::Stats>();

    bool read_battle_once = CHECK_BY == CheckBy::MODDED_SWITCH;
    while (true){
        const ResetVerdict decision = DECISION;
        if (decision != ResetVerdict::WAIT){
            env.log(decision == ResetVerdict::KEEP ? "You keep this one." : "Not this one, you say.", COLOR_BLUE);
            return decision;
        }
        if (!read_battle_once){
            context.wait_for(500ms);
            continue;
        }

        BattleMenuDetector battle(env.console, env.console, true);
        if (wait_until(env.console, context, std::chrono::seconds(1), {{battle}}) < 0){
            continue;
        }
        env.log("A battle has started. Reading it...");
        std::string error;
        try{
            const std::unique_ptr<GameMemory> memory = connect_to_game(env.console, context, SYSBOT_ADDRESS, ADDRESS_FIELD);
            const std::vector<BoxPokemon> wild = read_battle(*memory);
            for (const BoxPokemon& pokemon : wild){
                env.log("Pokedex #" + std::to_string(pokemon.species) + ": " + stats_text(stats_of(pokemon)), COLOR_BLUE);
            }
            const ResetVerdict verdict = verdict_of_battle(wild, ENAMORUS, ivs);
            if (verdict != ResetVerdict::WAIT){
                stats.read++;
                env.update_stats();
                env.log(verdict == ResetVerdict::KEEP ? "These are the IVs you want!" : "Not the IVs you want.", COLOR_BLUE);
                return verdict;
            }
            //  Something else attacked: the player ends that battle first.
            env.log("Enamorus is not in this battle.", COLOR_ORANGE);
            context.wait_for(std::chrono::seconds(20));
        }catch (OperationFailedException& e){
            error = e.message();
        }catch (UserSetupError& e){
            error = e.message();
        }
        if (!error.empty()){
            //  Enamorus is in front of the player now: do not stop here.
            stats.errors++;
            env.update_stats();
            env.log("The IVs could not be read: " + error + " Decide yourself with \"Your Decision\".", COLOR_RED);
            read_battle_once = false;
        }
    }
}


void EnamorusReset::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    EnamorusReset_Descriptor::Stats& stats = env.current_stats<EnamorusReset_Descriptor::Stats>();

    IvRange ivs[6];
    if (CHECK_BY == CheckBy::MODDED_SWITCH){
        if (!parse_iv_ranges(IVS, ivs)){
            throw UserSetupError(env.logger(), "The IVs must be six: a number from 0 to 31, a range such as 20-31, or x for any.");
        }
        //  Better now than after the first trip.
        connect_to_game(env.console, context, SYSBOT_ADDRESS, ADDRESS_FIELD);
    }

    //  Connect the controller.
    require_player(env.console, context, BUTTON_LCLICK);

    bool fresh_from_reset = false;
    size_t failures = 0;
    while (true){
        stats.attempts++;
        env.update_stats();
        send_program_status_notification(env, NOTIFICATION_STATUS);
        try{
            travel(env, context, fresh_from_reset);
            failures = 0;
        }catch (OperationFailedExceptionWithScreenshot& e){
            stats.errors++;
            env.update_stats();
            if (++failures >= 5){
                throw;
            }
            e.send_recoverable_error_notif_and_telemetry_report(env, NOTIFICATION_ERROR_RECOVERABLE);
            pbf_press_button(context, BUTTON_HOME, 160ms, GameSettings::instance().GAME_TO_HOME_DELAY0);
            fresh_from_reset = reset_game_from_home(env, env.console, context);
            continue;
        }

        DECISION.set(ResetVerdict::WAIT);
        env.log("Your turn. Change \"Your Decision\" when you know enough.", COLOR_BLUE);
        send_program_notification(
            env, NOTIFICATION_YOUR_TURN,
            COLOR_GREEN,
            "Your Turn: Enamorus",
            {}, "",
            env.console.video().snapshot()
        );
        const ResetVerdict verdict = wait_for_verdict(env, context, ivs);
        DECISION.set(ResetVerdict::WAIT);
        if (verdict == ResetVerdict::KEEP){
            break;
        }

        pbf_press_button(context, BUTTON_HOME, 160ms, GameSettings::instance().GAME_TO_HOME_DELAY0);
        fresh_from_reset = reset_game_from_home(env, env.console, context);
    }

    env.update_stats();
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, "Now it is up to you: catch it if you did not yet, and save.");
}



namespace{

BoxPokemon wild_one(uint16_t species, int attack, int speed){
    BoxPokemon pokemon;
    pokemon.empty = species == 0;
    pokemon.species = species;
    for (int& iv : pokemon.ivs){
        iv = 31;
    }
    pokemon.ivs[1] = attack;
    pokemon.ivs[5] = speed;
    return pokemon;
}

class Test_EnamorusReset : public UnitTest{
public:
    Test_EnamorusReset() : UnitTest("PokemonLA::EnamorusReset - keep or reset"){}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        IvRange ivs[6];
        if (!parse_iv_ranges("x 0 x x x 0-5", ivs)){
            return "the IVs of the test";
        }
        struct Case{
            const char* name;
            std::vector<BoxPokemon> wild;
            ResetVerdict wanted;
        };
        const Case CASES[] = {
            {"nobody", {}, ResetVerdict::WAIT},
            {"only another one", {wild_one(412, 0, 0)}, ResetVerdict::WAIT},
            {"an empty place", {wild_one(0, 0, 0)}, ResetVerdict::WAIT},
            {"0 and 0", {wild_one(ENAMORUS, 0, 0)}, ResetVerdict::KEEP},
            {"the end of the range", {wild_one(ENAMORUS, 0, 5)}, ResetVerdict::KEEP},
            {"Attack 1", {wild_one(ENAMORUS, 1, 0)}, ResetVerdict::RESET},
            {"Speed 6", {wild_one(ENAMORUS, 0, 6)}, ResetVerdict::RESET},
            {"with another one", {wild_one(412, 31, 31), wild_one(ENAMORUS, 0, 3)}, ResetVerdict::KEEP},
        };
        for (const Case& item : CASES){
            if (verdict_of_battle(item.wild, ENAMORUS, ivs) != item.wanted){
                return std::string("wrong verdict: ") + item.name;
            }
        }
        return true;
    }
};

}

void add_tests_EnamorusReset(UnitTestDatabase& database){
    database.add<Test_EnamorusReset>();
}



}
}
}
