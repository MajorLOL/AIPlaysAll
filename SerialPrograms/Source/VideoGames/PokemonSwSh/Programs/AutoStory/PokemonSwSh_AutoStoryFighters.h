/*  PokemonSwSh AutoStory: who fights, and what their moves are worth
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The player's own three come from the Max Lair, where each species has the
 *  same four moves, always in the same order. So its name is enough to know them.
 *
 *  Held to a real picture: the names and the rows of balls next to the battle
 *  menu, and the names in the list of the Pokemon as the X menu shows it. Not seen
 *  on a real screen: the ball of one who fainted (any that is not red and white is
 *  taken for one), and that list in a battle.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryFighters_H
#define PokemonAutomation_PokemonSwSh_AutoStoryFighters_H

#include <stddef.h>
#include <array>
#include <optional>
#include <string>
#include "CommonFramework/Language.h"
#include "VideoGames/PokemonSwSh/Programs/Battles/PokemonSwSh_BattleRunner.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
    class Logger;
namespace NintendoSwitch{
namespace PokemonSwSh{


//  What the battle menu shows of both sides.
struct StoryFighters{
    //  The species, such as "mr-mime". Empty: not read.
    std::string own = {};
    std::string foe = {};
    //  How many can still fight. None: not read, or a wild Pokemon.
    std::optional<size_t> own_left = std::nullopt;
    std::optional<size_t> foe_left = std::nullopt;
    bool double_battle = false;
};

//  From a frame with the battle menu. Slow (OCR).
StoryFighters read_story_fighters(Logger& logger, Language language, const ImageViewRGB32& frame);

//  From the row of balls in the corner of one side.
std::optional<size_t> read_story_fighters_left(const ImageViewRGB32& frame, bool own);

//  The species on a row of the list of the Pokemon. Empty: not read. Slow (OCR).
std::string read_story_party_name(Logger& logger, Language language, const ImageViewRGB32& frame, size_t row);


//  The damage to expect of each move of "own" against "foe": 0 for one that does
//  none. With "foe" empty it is any opponent. None: the moves of "own" are not known.
std::optional<std::array<double, BATTLE_MOVES>> story_move_values(
    const std::string& own, const std::string& foe, const BattleMoment& moment
);
//  The best of the moves that can be used, also by what they did so far. None: the
//  moves are not known, or none of them does any damage.
std::optional<size_t> choose_story_move(
    const std::string& own, const std::string& foe, const BattleMoment& moment
);

//  Whether the attacks of "own" are about out of PP.
bool story_attacks_run_out(const std::string& own, const BattleMoment& moment);

//  How well "own" stands against "foe", more is better: what it does, and what the
//  types of "foe" do to it. None: its moves are not known.
std::optional<double> story_matchup(const std::string& own, const std::string& foe);
//  False: "own" can only do little to "foe".
bool story_can_hurt(const std::string& own, const std::string& foe);



}
}
}
#endif
