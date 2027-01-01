/*  PokemonLZA - Catch Fight
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <atomic>
#include <optional>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "VideoGames/PokemonLZA/Inference/Battles/PokemonLZA_BattleHudDetectors.h"
#include "VideoGames/PokemonLZA/Inference/Battles/PokemonLZA_RunFromBattleDetector.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_OverworldPartySelectionDetector.h"
#include "VideoGames/PokemonLZA/Options/PokemonLZA_BattleAIOption.h"
#include "PokemonLZA_CatchFight.h"
#include "PokemonLZA_TrainerBattle.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;


const char* to_string(FightEnd end){
    switch (end){
    case FightEnd::AFTER_BALL:  return "the fight ended after a ball";
    case FightEnd::LOST:        return "the fight ended without a ball, or was lost";
    case FightEnd::GONE:        return "the fight was won without a ball, or the wild Pokemon left";
    case FightEnd::NEVER_BEGAN: return "the fight did not begin";
    case FightEnd::STUCK:       return "neither the battle nor the city came back";
    case FightEnd::TIME_UP:     return "the fight took too long";
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "Unknown end of a fight.");
}


FightEnd fight_and_catch(const CatchFightHooks& hooks, size_t misses_before_ball){
    if (!hooks.wait_for_battle()){
        return FightEnd::NEVER_BEGAN;
    }
    size_t misses = 0;
    bool left_battle = false;
    bool landed = false;    //  Since the last ball.
    bool sent_next = false;
    while (!hooks.time_is_up()){
        switch (hooks.look()){
        case FightScreen::BATTLE:
            break;
        case FightScreen::OVERWORLD:
            //  Between two phases of Zygarde the battle can be gone for a moment.
            if (left_battle){
                return !hooks.lost || hooks.lost(/*after_ball=*/false) ? FightEnd::LOST : FightEnd::GONE;
            }
            left_battle = true;
            hooks.wait_a_moment();
            continue;
        case FightScreen::NOTHING:
            return FightEnd::STUCK;
        }
        left_battle = false;

        if (hooks.attack()){
            misses = 0;
            landed = true;
            continue;
        }
        misses++;
        if (misses < misses_before_ball){
            continue;
        }
        if (hooks.send_next && !landed && !sent_next){
            hooks.send_next();
            sent_next = true;
            misses = misses_before_ball - 1;
            continue;
        }
        misses = 0;
        landed = false;
        sent_next = false;

        hooks.throw_ball();
        switch (hooks.look_after_ball()){
        case FightScreen::BATTLE:
            break;
        case FightScreen::OVERWORLD:
            if (!hooks.lost){
                return FightEnd::AFTER_BALL;
            }
            if (hooks.lost(/*after_ball=*/true)){
                return FightEnd::LOST;
            }
            //  Or between two phases.
            hooks.wait_a_moment();
            if (hooks.look() != FightScreen::BATTLE){
                return FightEnd::AFTER_BALL;
            }
            break;
        case FightScreen::NOTHING:
            return FightEnd::STUCK;
        }
    }
    return FightEnd::TIME_UP;
}


namespace{

//  `went_black`: set when the picture was black in between.
FightScreen mash_until_known(
    ConsoleHandle& console, ProControllerContext& context,
    Button button, Milliseconds limit, bool& went_black
){
    //  The party can show in a battle too: the battle comes first.
    RunFromBattleWatcher battle_menu(COLOR_GREEN, &console.overlay(), 10ms);
    OverworldPartySelectionWatcher overworld(COLOR_WHITE, &console.overlay(), 300ms);
    //  Never ends the wait.
    class BlackLook : public VisualInferenceCallback{
    public:
        BlackLook()
            : VisualInferenceCallback("CatchFightBlack")
        {}
        virtual void make_overlays(VideoOverlaySet&) const override{}
        virtual bool process_frame(const ImageViewRGB32& frame, WallClock) override{
            m_seen = m_seen || m_black.detect(frame);
            return false;
        }
        bool seen() const{
            return m_seen;
        }

    private:
        BlackScreenDetector m_black;
        std::atomic<bool> m_seen = false;
    };
    BlackLook black;
    context.wait_for_all_requests();
    const int ret = run_until<ProControllerContext>(
        console, context,
        [&](ProControllerContext& scope){
            pbf_mash_button(scope, button, limit);
        },
        {battle_menu, overworld, black}
    );
    context.wait_for_all_requests();
    went_black = went_black || black.seen();
    switch (ret){
    case 0:  return FightScreen::BATTLE;
    case 1:  return FightScreen::OVERWORLD;
    default: return FightScreen::NOTHING;
    }
}

}  // namespace


FightEnd fight_and_catch(
    ProgramEnvironment& env, ConsoleHandle& console, ProControllerContext& context,
    BattleAIOption& battle_ai, const BallThrowOptions& ball,
    size_t misses_before_ball, Milliseconds time_limit, bool whole_team
){
    TrainerBattleState battle_state(battle_ai);
    WallClock deadline = WallClock::max();
    //  A lost battle ends in black. So can a catch, but not with the HP near empty.
    bool went_black = false;
    std::optional<double> hp;
    size_t sent_out = 0;
    const auto look = [&](Button button){
        const FightScreen screen = mash_until_known(console, context, button, 60s, went_black);
        if (screen == FightScreen::BATTLE){
            went_black = false;
            const VideoSnapshot frame = console.video().snapshot();
            if (const std::optional<double> read = frame ? read_lead_hp(*frame.frame) : std::nullopt){
                hp = read;
            }
        }
        return screen;
    };
    CatchFightHooks hooks{
        .wait_for_battle = [&]{
            RunFromBattleWatcher battle_menu(COLOR_GREEN, &console.overlay(), 10ms);
            context.wait_for_all_requests();
            const int ret = run_until<ProControllerContext>(
                console, context,
                [](ProControllerContext& scope){
                    pbf_mash_button(scope, BUTTON_A, 90s);
                },
                {battle_menu}
            );
            context.wait_for_all_requests();
            deadline = current_time() + time_limit;
            return ret == 0;
        },
        .look = [&]{
            return look(BUTTON_B);
        },
        .attack = [&]{
            return battle_state.attempt_one_attack(env, console, context);
        },
        .throw_ball = [&]{
            console.log_info("Nothing to lock on to: throwing a ball.");
            console.overlay().add_log("Throwing a Ball");
            throw_ball(context, ball);
        },
        .look_after_ball = [&]{
            return look(BUTTON_A);
        },
        .wait_a_moment = [&]{
            context.wait_for(5s);
        },
        .time_is_up = [&]{
            return current_time() >= deadline;
        },
    };
    if (whole_team){
        hooks.send_next = [&]{
            console.log_info("Nothing to lock on to: sending out the next Pokemon.");
            if (sent_out++ % 2 == 1){
                pbf_press_dpad(context, DPAD_RIGHT, 160ms, 200ms);
            }
            pbf_press_dpad(context, DPAD_UP, 160ms, 600ms);
            context.wait_for_all_requests();
        };
        hooks.lost = [&](bool after_ball){
            constexpr double NEAR_EMPTY = 0.1;
            return went_black && (!after_ball || (hp && *hp <= NEAR_EMPTY));
        };
    }
    const FightEnd end = fight_and_catch(hooks, misses_before_ball);
    console.log_info(std::string("The catch: ") + to_string(end) + ".");
    return end;
}



}
}
}
