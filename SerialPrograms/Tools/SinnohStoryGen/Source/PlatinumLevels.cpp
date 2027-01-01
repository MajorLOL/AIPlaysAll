/*  Sinnoh Story Generator: how strong the starter has to be, for Platinum
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  All levels in one place, so they are easy to change. They come from many
 *  simulated battles of each starter against each leader, with the items of the
 *  story and two weak helpers behind it. Nobody is asked to fight below the best
 *  Pokemon of the other side, though the simulation sometimes says it can be
 *  done, and a level never goes down from one fight to the next. A row also has
 *  to do for the fights that come before the next training.
 *
 *  With these levels nine of ten tries are won, but for two of them eight of ten:
 *  Turtwig against Candice (it would take level 67) and Piplup against Gardenia
 *  (33). One more try takes minutes, each more level twenty wild battles or more.
 *  The trainers beside the way, whom the story beats too, give most of what is
 *  asked here: see README.md for the wild battles that are left.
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
    {"Route 202",                            7,  7,  7},
    {"Route 203",                           11,  9,  9},
    {"Roark",                               16, 16, 16},
    {"Mars",                                18, 17, 18},
    {"Gardenia",                            28, 24, 31},    //  And Commander Jupiter
    {"Fantina",                             35, 35, 36},    //  And the rival on the way out
    {"Maylene",                             35, 35, 36},
    {"Crasher Wake",                        43, 40, 37},    //  And the rival before him
    {"Cyrus in Celestic Town",              43, 40, 37},
    {"Byron",                               43, 41, 41},    //  And the rival before him
    {"Saturn at Lake Valor",                43, 41, 41},    //  And Mars at Lake Verity
    {"Candice",                             62, 45, 44},
    {"Cyrus and Saturn in Veilstone City",  62, 48, 47},
    {"Mars and Jupiter at Spear Pillar",    67, 63, 54},    //  And Cyrus and Giratina: no wild ones there
    {"Volkner",                             67, 63, 64},
    {"The Pokemon League",                  68, 68, 65},    //  From the rival to the Champion
};

int platinum_level(const std::string& fight, int starter){
    for (const FightLevel& item : LEVELS){
        if (fight == item.fight){
            return starter == 387 ? item.turtwig : starter == 390 ? item.chimchar : item.piplup;
        }
    }
    throw WorldError("no level for the fight \"" + fight + "\"");
}


}
}
