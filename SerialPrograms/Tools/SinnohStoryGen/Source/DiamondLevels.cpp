/*  Sinnoh Story Generator: how strong the starter has to be, for Diamond and Pearl
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  From simulated battles, as those of PlatinumLevels.cpp: the program's own choice
 *  of moves and items against the trainers of the decompilation, one starter with
 *  its helpers, and the bag, moves, HP and PP that the story gives at that point.
 *  A level is the lowest that won nine of ten battles (100 to 300 for each level).
 *  Nobody is asked to fight below the best Pokemon of the other side, and a level
 *  never goes down. Diamond and Pearl have the same trainers. They choose their moves
 *  with less care than those of Platinum, so most levels are lower than there.
 *
 *  The trainers beside the way, whom the story beats too, give most of it: a starter
 *  has at least 37 when it comes to Maylene, 46 at Fantina, 58 at Candice, 61 at Spear
 *  Pillar and 67 at Victory Road. So wild battles are left only on Route 202, for Roark
 *  (Chimchar and Piplup) and for Gardenia (Turtwig and Piplup). The rows from Maylene
 *  on are there for a starter that missed some of those trainers.
 *
 *  In 300 whole stories of each starter with these levels, every fight was won at the
 *  first try in nine of ten or more, and so was the League in one go. The closest ones:
 *  Chimchar against Roark and the Champion, Turtwig against the first rival and Jupiter.
 *
 *  A row also has to do for the fights that come before the next training, with what
 *  the trainers in between bring: two levels from Gardenia to Jupiter (who wants 30 of
 *  Turtwig), four on Victory Road (the League wants 70 of Chimchar).
 *
 */

#include "Story.h"

#include <string>

namespace PokemonAutomation{
namespace SinnohStoryGen{


struct FightLevel{
    const char* fight;
    int turtwig, chimchar, piplup;
};
static const FightLevel LEVELS[] = {
    {"Route 202",                            7,  7,  7},    //  5 would do, but this becomes the 9 for the rival
    {"Route 203",                            9,  9,  9},
    {"Roark",                               14, 16, 16},
    {"Mars",                                18, 16, 18},
    {"Gardenia",                            28, 22, 27},    //  And Jupiter in Eterna City, the rival in Hearthome City
    {"Maylene",                             32, 30, 30},
    {"Crasher Wake",                        32, 30, 30},    //  And the rival after him
    {"Fantina",                             40, 36, 36},
    {"Byron",                               40, 39, 39},    //  And the rival before him
    {"Saturn at Lake Valor",                40, 39, 39},    //  And Mars at Lake Verity
    {"Candice",                             50, 42, 42},
    {"Cyrus and Saturn in Veilstone City",  50, 43, 43},
    {"Mars and Jupiter at Spear Pillar",    53, 51, 48},    //  And Cyrus, and Dialga or Palkia
    {"Volkner",                             53, 51, 49},
    {"The Pokemon League",                  66, 67, 66},    //  Victory Road, and from the rival to the Champion
};

int diamond_level(const std::string& fight, int starter){
    for (const FightLevel& item : LEVELS){
        if (fight == item.fight){
            return starter == 387 ? item.turtwig : starter == 390 ? item.chimchar : item.piplup;
        }
    }
    throw WorldError("no level for the fight \"" + fight + "\"");
}


}
}
