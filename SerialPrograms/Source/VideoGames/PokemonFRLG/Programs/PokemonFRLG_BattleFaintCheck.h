/*  Battle Faint Check
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  BattleFaintWatcher and BattleOpponentFaintWatcher fire when a side's
 *  name/level/HP box has not been seen for a while (2 s and 1 s). That is
 *  how a faint looks, but it is not the only thing that looks like it:
 *  - Fly and Dig (and Bounce, Dive) take the Pokemon off the screen for a
 *    turn (tip from the Pokemon Automation Discord, 17 Nov 2026). In the
 *    game code (pret/pokefirered) only the Pokemon's sprite goes, its box
 *    stays, but nobody has tested this on a real Switch yet;
 *  - a box that is not recognised for a moment (a report of 17 Nov 2026,
 *    PickupFarmer: "Player Pokemon fainted" ~2 s after every one-hit KO,
 *    while the wild Pokemon was the one that fainted).
 *
 *  confirm_battle_faint() is called right after such a watcher fired. It
 *  presses nothing and watches what the game does next:
 *  - the battle menu comes back, or the box comes back: nobody fainted;
 *  - the opponent's box goes (when ours was the one missing): the opponent
 *    fainted;
 *  - the game waits for a press (the red arrow of the battle text) or the
 *    time is up: decided by the picture at that moment. The opponent's box
 *    gone = the opponent fainted; ours gone and theirs there = ours fainted.
 *  A real faint stops at text that waits for a press ("gained ... EXP.
 *  Points!", "Use next POKeMON?"), so nothing comes back without a press.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_BattleFaintCheck_H
#define PokemonAutomation_PokemonFRLG_BattleFaintCheck_H

#include <chrono>

namespace PokemonAutomation{

template <typename Type> class ControllerContext;

namespace NintendoSwitch{

class ConsoleHandle;
class ProController;
using ProControllerContext = ControllerContext<ProController>;

namespace PokemonFRLG{


enum class BattleFaintSide{
    PLAYER,
    OPPONENT,
};

enum class BattleFaintCheck{
    PLAYER_FAINTED,
    OPPONENT_FAINTED,
    NOBODY_FAINTED,     //  The box or the battle menu came back (Fly, Dig, a missed frame).
};

const char* battle_faint_check_name(BattleFaintCheck result);

//  Call right after BattleFaintWatcher (gone = PLAYER) or
//  BattleOpponentFaintWatcher (gone = OPPONENT) fired. Presses no buttons.
BattleFaintCheck confirm_battle_faint(
    ConsoleHandle& console, ProControllerContext& context,
    BattleFaintSide gone,
    std::chrono::milliseconds max_wait = std::chrono::milliseconds(8000)
);


}
}
}
#endif
