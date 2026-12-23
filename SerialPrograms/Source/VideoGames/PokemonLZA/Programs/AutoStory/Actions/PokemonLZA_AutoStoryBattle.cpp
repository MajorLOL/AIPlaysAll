/*  PokemonLZA AutoStory - Story battles
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <format>
#include <string>
#include "Common/Cpp/PrettyPrint.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonTools/ScreenMachine/ScreenObservation.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "VideoGames/PokemonLZA/Inference/Battles/PokemonLZA_BattleHudDetectors.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_StoryDialogDetector.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryConsoleBackend.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_TrainerBattle.h"
#include "PokemonLZA_AutoStoryBattle.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;

namespace{

//  About a tenth of the bar: 1 HP of 19 reads 0.04, a full bar 0.89.
constexpr double NEAR_EMPTY_HP = 0.1;

} // namespace


bool BattleLossWatch::update(bool black_fade, std::optional<double> lead_hp){
    if (lead_hp){
        m_last_hp = lead_hp;
    }
    return black_fade && m_last_hp && *m_last_hp <= NEAR_EMPTY_HP;
}


std::optional<Pokemon::StoryFailure> fight_story_battle(
    StoryEnv& env, PlzaBackend& backend, bool allow_loss, Milliseconds timeout
){
    TrainerBattleState battle_state(env.battle_ai);
    //  Of moves that are as good, the next one each time: the one just used
    //  is on its cooldown.
    battle_state.set_alternate_ties(true);
    StoryDialogDetector any_dialog;
    BattleLossWatch loss;
    const WallClock deadline = current_time() + timeout;
    bool attacked = false;
    while (true){
        const ScreenObservation look = backend.observe();
        if (look.events.has(ScreenEvent::SWITCH_HOME_MENU)){
            return Pokemon::game_not_running_failure();
        }
        const ImageRGB32* frame = look.frame && *look.frame ? look.frame->frame.get() : nullptr;
        const std::optional<double> lead_hp = frame ? read_lead_hp(*frame) : std::nullopt;
        if (loss.update(look.events.has(ScreenEvent::FADE_BLACK), lead_hp) && !allow_loss){
            const std::string hp = tostr_fixed(*loss.last_hp() * 100, 0);
            backend.log(std::format("[PLZA] story_battle: a black fade, the lead's HP bar last read {}%: the battle is lost.", hp));
            return Pokemon::StoryFailure{.code = "battle_lost", .detail =
                std::format("a black fade with the lead's HP bar at {}%: the battle was lost", hp)
            };
        }
        const bool dialog = frame && any_dialog.detect(*frame);
        if (dialog && attacked){
            return std::nullopt;
        }
        if (current_time() > deadline){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "fight_story_battle(): no dialogue after the battle within the timeout.",
                env.env.console
            );
        }
        if (dialog || !battle_state.attempt_one_attack(env.env, env.env.console, env.context)){
            if (!attacked){
                pbf_press_button(env.context, BUTTON_A, /*hold=*/160ms, /*release=*/400ms);
            }
            continue;
        }
        attacked = true;
    }
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
