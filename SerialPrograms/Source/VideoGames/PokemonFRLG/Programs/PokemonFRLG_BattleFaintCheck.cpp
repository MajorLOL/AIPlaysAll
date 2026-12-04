/*  Battle Faint Check
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_BattleDialogs.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_BattlePokemonDetector.h"
#include "PokemonFRLG_BattleFaintCheck.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


const char* battle_faint_check_name(BattleFaintCheck result){
    switch (result){
    case BattleFaintCheck::PLAYER_FAINTED:
        return "our Pokemon fainted";
    case BattleFaintCheck::OPPONENT_FAINTED:
        return "the opponent fainted";
    case BattleFaintCheck::NOBODY_FAINTED:
        return "nobody fainted";
    }
    return "?";
}


namespace{

//  The box of a side seen again for half a second: still in the battle.
class BattlePokemonBackWatcher : public DetectorToFinder<BattlePokemonDetector>{
public:
    BattlePokemonBackWatcher(Color color)
        : DetectorToFinder("BattlePokemonBackWatcher", std::chrono::milliseconds(500), color)
    {}
};
class BattleOpponentBackWatcher : public DetectorToFinder<BattleOpponentDetector>{
public:
    BattleOpponentBackWatcher(Color color)
        : DetectorToFinder("BattleOpponentBackWatcher", std::chrono::milliseconds(500), color)
    {}
};

//  The decision from one picture: the opponent's box gone = the opponent
//  fainted (it is only hidden when it faints or is called back); else ours
//  gone = ours fainted; both there = nobody.
BattleFaintCheck decide_from_picture(ConsoleHandle& console, BattleFaintSide gone){
    VideoSnapshot screen = console.video().snapshot();
    if (!screen){
        console.log("Faint check: no picture. Keeping what the watcher saw.", COLOR_ORANGE);
        return gone == BattleFaintSide::PLAYER
            ? BattleFaintCheck::PLAYER_FAINTED
            : BattleFaintCheck::OPPONENT_FAINTED;
    }
    BattlePokemonDetector player(COLOR_YELLOW);
    BattleOpponentDetector opponent(COLOR_YELLOW);
    const bool player_box = player.detect(screen);
    const bool opponent_box = opponent.detect(screen);
    console.log(
        std::string("Faint check, picture: our box ") + (player_box ? "seen" : "not seen") +
        ", the opponent's box " + (opponent_box ? "seen" : "not seen") + "."
    );
    if (!opponent_box){
        if (!player_box && gone == BattleFaintSide::PLAYER){
            console.log(
                "Faint check: both boxes gone. Taking it as the opponent fainting "
                "(our box was the one not recognised).",
                COLOR_ORANGE
            );
        }
        return BattleFaintCheck::OPPONENT_FAINTED;
    }
    if (!player_box){
        return BattleFaintCheck::PLAYER_FAINTED;
    }
    return BattleFaintCheck::NOBODY_FAINTED;
}

}


BattleFaintCheck confirm_battle_faint(
    ConsoleHandle& console, ProControllerContext& context,
    BattleFaintSide gone,
    std::chrono::milliseconds max_wait
){
    const bool player_side = gone == BattleFaintSide::PLAYER;
    console.log(
        std::string("Faint check: ") + (player_side ? "our" : "the opponent's") +
        " box is gone. Watching without pressing anything (Fly or Dig hide the Pokemon for a turn)..."
    );
    context.wait_for_all_requests();

    BattleMenuWatcher battle_menu(COLOR_YELLOW);
    BattlePokemonBackWatcher player_back(COLOR_YELLOW);
    BattleOpponentBackWatcher opponent_back(COLOR_YELLOW);
    BattleOpponentFaintWatcher opponent_gone(COLOR_YELLOW);
    AdvanceBattleDialogWatcher waits_for_press(COLOR_YELLOW);

    std::vector<PeriodicInferenceCallback> callbacks{battle_menu, waits_for_press};
    if (player_side){
        callbacks.emplace_back(player_back);
        callbacks.emplace_back(opponent_gone);
    }else{
        callbacks.emplace_back(opponent_back);
    }

    const int ret = run_until<ProControllerContext>(
        console, context,
        [max_wait](ProControllerContext& context){
            pbf_wait(context, max_wait);
            context.wait_for_all_requests();
        },
        callbacks
    );

    BattleFaintCheck result = BattleFaintCheck::NOBODY_FAINTED;
    switch (ret){
    case 0:
        console.log("Faint check: the battle menu came back. Nobody fainted (Fly, Dig or a missed frame).", COLOR_BLUE);
        result = BattleFaintCheck::NOBODY_FAINTED;
        break;
    case 2:
        console.log(player_side
            ? "Faint check: our box came back. Our Pokemon did not faint."
            : "Faint check: the opponent's box came back. It did not faint.",
            COLOR_BLUE
        );
        result = BattleFaintCheck::NOBODY_FAINTED;
        break;
    case 3:
        console.log(
            "Faint check: the opponent's box went after ours. The opponent fainted "
            "(our box was not recognised).",
            COLOR_ORANGE
        );
        result = BattleFaintCheck::OPPONENT_FAINTED;
        break;
    default:
        //  1: the battle text waits for a press. -1: time is up.
        console.log(ret == 1
            ? "Faint check: the battle text waits for a press."
            : "Faint check: nothing changed while waiting."
        );
        result = decide_from_picture(console, gone);
        break;
    }
    console.log(std::string("Faint check: ") + battle_faint_check_name(result) + ".");
    return result;
}


}
}
}
