/*  Sinnoh Story Generator: the guide to Diamond and Pearl, as far as it is written by hand
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "PlatinumGuide.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


const char* diamond_guide_head(){
    return R"MD(# Diamond and Pearl Auto Story: the chapters

<!-- Made by sinnoh_storygen chapter-guide (SerialPrograms/Tools/SinnohStoryGen). Do not edit by hand: change DiamondGuide.cpp or the story there and run it again. -->

*Experimental.* What the Auto Story of Pokémon Diamond and Pokémon Pearl (the American versions) does in each part of the story, from a new game to the Hall of Fame, and where the player is when that part starts. Use it to find where to go on after a stop.

The story was made and played in a model of the game on a computer, from the maps and scripts that [pret/pokediamond](https://github.com/pret/pokediamond) describes. What the model does not know stops it, so the way is complete on paper. Nobody has seen any of it in the real game yet.

Each part is a **checkpoint**. It starts from the save at the end of the one before it. Most of them end healed, in front of a Pokémon Center. There is a save before every hard battle; where no nurse is near, the program heals the party from the bag first.

**Both versions walk the same way**, tile by tile, and meet the same trainers. Only the Pokémon at Spear Pillar is another one: Dialga in Diamond, Palkia in Pearl.

## The party

- **The starter fights.** All three play the same story: they walk the same way, and only the rival's team, the partner in three battles, the levels to train to and some of the machines are not the same.
- **The Bidoof of Route 202** learns Rock Smash and Cut.
- **The Bibarel of Route 209** learns Strength, Surf, Rock Climb and Waterfall.

Both live there in both versions and at every hour of the day. Nobody learns Fly or Defog: the story walks, also through the fog of Route 210, and takes the Bicycle only where the game wants it.

The starter learns moves from these machines, unless the program finds that it has four better ones:

| Machine | From | For |
|---|---|---|
| TM88 Pluck | a house in Floaroma Town | Piplup |
| TM86 Grass Knot | Gardenia | all three |
| TM27 Return | the fourth floor of the Lost Tower | all three |
| TM40 Aerial Ace | the beach of Route 213 | Piplup |
| HM03 Surf | the ruins of Celestic Town | Piplup |
| TM65 Shadow Claw | Fantina | Chimchar |
| TM91 Flash Cannon | Byron | Piplup |
| TM13 Ice Beam | Route 216, up a wall of rock | Piplup |
| TM80 Rock Slide | Mt. Coronet, up a wall of rock | Turtwig and Chimchar |

## The levels

Most of the experience comes from trainers. The story goes up to nearly everyone who stands close to the way, and that also pays for the medicine. Where it is not enough, the program trains in the grass or in a cave near a Pokémon Center until the starter has the level for what comes next. On paper that takes about 40 wild battles in the whole story for Turtwig, 7 for Chimchar and 30 for Piplup, most of them before Gardenia. The other rows of the table are there to be safe.

The numbers come from simulated battles against the trainers of these two games, with medicine and X items from the shops. At these levels the starter wins every fight at the first try at least nine times out of ten.

Three Rare Candies lie close to the way. One is for Candice, and two are for the Pokémon League.

)MD";
}


}
}
