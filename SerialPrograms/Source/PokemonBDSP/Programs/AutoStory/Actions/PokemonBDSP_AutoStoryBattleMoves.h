/*  BDSP AutoStory - Battle moves
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Adapted from PokemonAutomation/Arduino-Source#1717 by Developer-Butters.
 *
 *  Which move to use: the move menu's names, read in the game's language,
 *  and PP, scored by the power of the early moves the starters and their
 *  foes have.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStoryBattleMoves_H
#define PokemonAutomation_PokemonBDSP_AutoStoryBattleMoves_H

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "PokemonBDSP/Programs/AutoStory/Detect/PokemonBDSP_AutoStoryBattleMenuReader.h"
#include "PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStoryTeams.h"
#include "PokemonBDSP_AutoStoryBattler.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  One move on the move menu as read: the slug of the move name dictionary
//  ("" when the name was not read) and the PP left (-1 when not read).
//  MoveListReader has a MoveSlot of its own in this namespace, hence the name.
struct StoryMoveSlot{
    std::string slug;
    int pp = -1;

    //  What the move in 0-based slot `slot` is taken for, for the log.
    std::string describe(size_t slot) const;
};

//  The Pokemon a battle's foe may send out, each by its types in lower case
//  ("rock", "ground"). The rival's starter is the one strong against ours, so
//  its types are told from our moves: `rival_starter`.
struct FoeTeam{
    std::vector<std::vector<std::string_view>> members = {};
    bool rival_starter = false;

    //  AIPlaysAll: the trainers after Floaroma Town, with what each of their
    //  Pokemon takes from a move. Then `members` is empty.
    std::vector<FoeMember> pokemon = {};
    //  A Leader, a Commander, Barry, the League: battle items are for these.
    bool boss = false;
    //  Dialga or Palkia: to catch with the Master Ball.
    bool legendary = false;
};

//  The foe team the story knows by `name` (a battle step's "foe"), if any.
//  AIPlaysAll: "trainer:315" by the number in Pokemon Diamond (Barry's is that
//  of our starter), "trainer:201+204" for two at once, and "legendary".
std::optional<FoeTeam> known_foe_team(std::string_view name);

//  The best of `slots`, 1-based: the most powerful one we know against
//  `foe`, and on a tie one that is not Normal (an early starter's own
//  type). Which of the foe's Pokemon is out is not read, so a move counts
//  as it does against the one that takes it worst; with no foe known every
//  move counts at its power. A move with no PP left is passed over. A move
//  whose name was not read is told by what the starters have in its slot
//  and the PP it has left, which rules out moves with less most PP; one
//  that might still be either comes after every attack, earliest first.
size_t choose_move(const std::vector<StoryMoveSlot>& slots, const FoeTeam& foe = {});

//  AIPlaysAll: the best move, 1-based, of our `own` (nullptr: a Pokemon that we do
//  not know) against `foes`: the one that is out, or each that may be. Power,
//  accuracy, type, our and their stats count, and a move with few uses is kept for
//  the battles that count. A name that was not read comes after every attack.
size_t choose_move(
    const std::vector<StoryMoveSlot>& slots, const OwnForm* own,
    const std::vector<FoeMember>& foes, BattleWeight weight
);

//  The names, in the story's language, and PP of the moves on the move
//  menu `moves` of `screen`.
std::vector<StoryMoveSlot> read_move_menu(const ImageViewRGB32& screen, const BattleMoveMenuState& moves);

//  Updates `slots` from `cache` for unread names. If any newly-read slot
//  differs from `cache`, the active Pokemon changed (e.g. a switch after a
//  faint) and unread slots are cleared instead of keeping the old Pokemon's.
void apply_remembered_moves(std::vector<StoryMoveSlot>& slots, std::array<std::string, 4>& cache);

//  Clears the cross-turn move-name cache used by pick_best_move().
void clear_remembered_moves();

//  AIPlaysAll: the names in that cache, "" where none was read.
std::array<std::string, 4> remembered_moves();

//  Whether the currently cached active move list contains `slug`.
bool remembered_move_includes(std::string_view slug);

//  The best move against `foe` on the move menu `moves` of `screen`,
//  1-based, as choose_move() picks from the names read in the game's
//  language and the PP left. Keeps a screenshot of the menu, labelled `label`.
//  AIPlaysAll: `own` is our Pokemon that is out, for story_battler().journey().
size_t pick_best_move(
    VideoStream& stream, const ImageViewRGB32& screen, const BattleMoveMenuState& moves,
    const FoeTeam& foe, const std::string& label, const OwnForm* own = nullptr
);

//  AIPlaysAll: how often these moves can still attack; -1 when a name or PP was not read.
int attack_uses(const std::vector<StoryMoveSlot>& slots);

//  AIPlaysAll: which of `slugs` the text on `image`, black on white, names; "" for
//  none or more than one. For the question whether to learn a move.
std::string read_move_in_text(Logger& logger, const ImageViewRGB32& image, const std::vector<std::string>& slugs);



} // namespace PokemonBDSP
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
