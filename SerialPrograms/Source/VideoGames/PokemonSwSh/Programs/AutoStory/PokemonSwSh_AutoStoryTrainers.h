/*  PokemonSwSh AutoStory: the trainers of the story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Who has to be beaten on Route 6 and from the fifth badge to the Champion,
 *  with their Pokemon, in the order of the story and for a player who chose
 *  Sobble. For the simulation that says which level the player needs
 *  (PokemonSwSh_AutoStoryLevels).
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryTrainers_H
#define PokemonAutomation_PokemonSwSh_AutoStoryTrainers_H

#include <stddef.h>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


enum class StoryVersion{
    BOTH,
    SWORD,
    SHIELD,
};

enum class StoryBattleKind{
    SINGLE,
    //  Two against two, both ours.
    DOUBLE,
    //  Two against two, Hop next to us.
    WITH_HOP,
};

enum class StoryMax{
    NO,
    DYNAMAX,
    GIGANTAMAX,
};

struct StoryFoe{
    //  Names as Pokemon Showdown writes them.
    std::string species;
    int level = 1;
    std::vector<std::string> moves;
    StoryMax max = StoryMax::NO;
    //  Only where it brings the weather that the battle is known for.
    std::string ability = {};
};

struct StoryBattle{
    std::string id;
    std::string title;
    StoryVersion version = StoryVersion::BOTH;
    StoryBattleKind kind = StoryBattleKind::SINGLE;
    //  The party is healed between the battle before this one and this one.
    bool healed = false;
    //  Dynamax works here, for both sides.
    bool dynamax = false;
    //  Potions that the trainer has.
    int restores = 0;
    //  Comes instead of the battle before it: which of the two sees the player.
    bool instead = false;
    //  In a battle of two against two the first two come out together.
    std::vector<StoryFoe> foes;
};

const std::vector<StoryBattle>& story_battles();
//  Hop's own in the battles next to him.
const std::vector<StoryFoe>& story_partner();

//  The base experience of a species in story_battles(), or 0.
int story_base_experience(const std::string& species);


}
}
}
#endif
