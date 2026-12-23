/*  PokemonLZA AutoStory - Story battles
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: dayfine's fight_story_battle() in a file of its own, with the
 *  loss check and the moves in turn of his later version for GamePilot
 *  (https://github.com/dayfine/GamePilot, plza/actions/story/lib/battle.ml).
 *
 */

#ifndef PokemonAutomation_PokemonLZA_AutoStoryBattle_H
#define PokemonAutomation_PokemonLZA_AutoStoryBattle_H

#include <optional>
#include "Common/Cpp/Time.h"
#include "Pokemon/AutoStory/Pokemon_StoryFailure.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryTypes.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

struct StoryEnv;


//  Whether a story battle was lost, from its looks: a black fade with the
//  lead's HP near empty when it was last read. A black fade with a healthy
//  or unread lead is a cutscene (a won battle can fade into a line).
class BattleLossWatch{
public:
    //  `lead_hp`: the filled share of the lead's HP bar on this look, if it
    //  read. Returns true on the look that shows the loss.
    bool update(bool black_fade, std::optional<double> lead_hp);

    const std::optional<double>& last_hp() const{
        return m_last_hp;
    }

private:
    std::optional<double> m_last_hp;
};

//  Fights a story battle until a post-battle dialogue box appears.
//  Fails as "battle_lost" on a loss, unless `allow_loss`.
//  Throws OperationFailedException if the battle does not finish within `timeout`.
std::optional<Pokemon::StoryFailure> fight_story_battle(
    StoryEnv& env, PlzaBackend& backend, bool allow_loss, Milliseconds timeout
);



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
