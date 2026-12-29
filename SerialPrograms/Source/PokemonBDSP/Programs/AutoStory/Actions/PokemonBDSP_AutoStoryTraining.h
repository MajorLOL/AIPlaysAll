/*  BDSP AutoStory - Training
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Wild battles in the grass where we stand until the lead has a level, with the
 *  nurse in between. And what the team needs before a checkpoint: a move from a
 *  TM, and the legendary Pokemon in front.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStoryTraining_H
#define PokemonAutomation_PokemonBDSP_AutoStoryTraining_H

#include <cstddef>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/AutoStory/Grid/Pokemon_GridStoryArgs.h"
#include "Pokemon/AutoStory/Pokemon_StoryFailure.h"
#include "PokemonBDSP_AutoStoryBattler.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


enum class TrainNext{
    BATTLE,
    HEAL,
    DONE,
    //  The level is never read, or does not go up.
    GIVE_UP,
};

//  What to do next, from what the last battle menu showed of our lead.
class TrainWatch{
public:
    explicit TrainWatch(int target);

    TrainNext next(const StoryBattler& battler);
    //  After a battle; `fainted`: the lead did.
    void fought(bool fainted);
    void healed();

private:
    const int m_target;
    int m_level = 0;
    bool m_fainted = false;
    size_t m_since_heal = 0;
    size_t m_since_level = 0;
    //  Visits to the nurse in a row after a battle in which the lead fainted.
    size_t m_faints = 0;
};

//  Trains until the lead has `level`, from the south tile of a column of grass (or
//  cave floor) with a wall below it, and ends there. `heal_trip`: to the nurse and back.
std::optional<Pokemon::StoryFailure> train_to_level(
    VideoStream& stream, ProControllerContext& context, int level,
    const std::function<std::optional<Pokemon::StoryFailure>()>& heal_trip
);


//  A TM for the lead: which one, and which of its four moves goes.
struct TeachPlan{
    std::string_view item;
    std::string_view move;
    size_t forget;
};
//  What to teach at this checkpoint; nothing when the moves are not known, when it
//  has the move, or when the four are better. `skip`: moves that did not work out.
std::optional<TeachPlan> plan_teaching(const StoryBattler& battler, const std::set<std::string>& skip);

//  Before the first step of a checkpoint, from the overworld. What does not work out
//  is logged and left: the story goes on with the team as it is.
void prepare_team(VideoStream& stream, ProControllerContext& context);


//  What of a shopping list is for our starter: X Attack for Torterra, X Sp. Atk for the
//  others (and for the legendary Pokemon), Flamethrower's TM for Infernape.
std::vector<Pokemon::StoryItem> shopping_for(const StoryBattler& battler, const std::vector<Pokemon::StoryItem>& items);

//  At the counter: buy_items() with that. A TM that is not sold is no failure.
std::optional<Pokemon::StoryFailure> buy_for_team(
    VideoStream& stream, ProControllerContext& context, const std::vector<Pokemon::StoryItem>& items
);



}
}
}
#endif
