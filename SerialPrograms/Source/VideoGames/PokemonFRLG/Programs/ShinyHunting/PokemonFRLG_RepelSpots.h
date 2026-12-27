/*  Repel Spots
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The Repel trick, worked out for every place of FireRed and LeafGreen.
 *  While a Repel is on, the game drops every wild Pokemon whose level is
 *  below that of the first party member that has not fainted. With the right
 *  level in the lead, only the strongest Pokemon of a place still appear: in
 *  the north of the Safari Zone, a Lv. 32 lead leaves only Venomoth, which
 *  is 1 in 20 there without a Repel.
 *
 *  This file has the numbers only: for a species, where a Repel helps, with
 *  which lead, and how much. The program is PokemonFRLG_ShinyHunt-Repel.
 *
 *  The species and levels of each place come from Pokemon Automation's
 *  EncounterSlots*.json. The chance of each slot, how often a place starts a
 *  battle, and the turns without one after a battle are the game's rules
 *  (read in pret's pokefirered; facts, no code of it).
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_RepelSpots_H
#define PokemonAutomation_PokemonFRLG_RepelSpots_H

#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


enum class RepelGround{
    GRASS,      //  Grass, or the floor of a cave or building.
    WATER,      //  Surfing.
};

struct RepelSlot{
    std::string species;
    int min_level;
    int max_level;
    double chance;          //  Of all wild Pokemon here (0 to 1).
};

struct RepelPlace{
    RepelGround ground;
    std::string location;   //  As in Locations.json.
    int encounter_rate;     //  The game's number for the place: 21 on most routes, 7 in most caves.
    std::vector<RepelSlot> wild;

    //  "grass/route_1", "surfing/route_19".
    std::string slug() const;
};

//  All places with wild Pokemon in the grass or on the water.
std::vector<RepelPlace> load_repel_places(bool leafgreen);

//  How often a place starts a battle: the game's number. 0: unknown place.
int repel_encounter_rate(RepelGround ground, const std::string& location);


struct RepelChance{
    double passes = 0;      //  The part of all wild Pokemon that still appears.
    double target = 0;      //  The part of all wild Pokemon that is the species, and appears.

    //  The part of the Pokemon that appear that is the species.
    double share() const{ return passes > 0 ? target / passes : 0; }
};

//  "lead_level" is 0 for no Repel.
RepelChance repel_chance(const RepelPlace& place, const std::string& species, int lead_level);

//  The species that still appear with a Repel and this lead.
std::vector<std::string> repel_species_left(const RepelPlace& place, int lead_level);

//  The mean time (seconds) of turning in place until a battle starts.
//  "illuminate": a Pokemon with Illuminate is first in the party (fainted
//  or not): the game then starts battles twice as often.
double repel_seconds_to_battle(const RepelPlace& place, int lead_level, bool illuminate);

//  Encounters of the species in an hour of turning in place, with the time
//  each battle takes (an estimate).
double repel_species_per_hour(const RepelPlace& place, const std::string& species, int lead_level, bool illuminate);


//  Hunting one species at one place with a Repel.
struct RepelHunt{
    const RepelPlace* place;
    int lead_level;         //  The best level of the lead.
    int lead_level_min;     //  The levels around it that do nearly as well.
    int lead_level_max;
    RepelChance chance;     //  With that lead and a Repel.
    double per_hour;
    double normal_share;    //  The same place without a Repel.
    double normal_per_hour;
};

//  The places where a Repel helps to find this species, the best first.
//  Empty if it helps nowhere, or if some other place gives more without a
//  Repel. "places" must outlive the result.
std::vector<RepelHunt> repel_hunts(const std::vector<RepelPlace>& places, const std::string& species);

//  The most encounters of the species in an hour without a Repel, over all
//  places. "best" is that place (nullptr if it is nowhere).
double best_normal_per_hour(const std::vector<RepelPlace>& places, const std::string& species, const RepelPlace*& best);

//  The species for which repel_hunts() has a place, by slug.
std::vector<std::string> repel_species(const std::vector<RepelPlace>& places);


void add_tests_RepelSpots(UnitTestDatabase& database);



}
}
}
#endif
