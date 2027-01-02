/*  Story Training Trip
 *
 *  AIPlaysAll's own.
 *
 *  Better places to train the starter than around the Pokemon Center where the story is: the player
 *  flies there, and rides there the first time, the way that the story rides it later on. It heals
 *  there, and saves where the story goes on.
 *
 *  The story does not need them. If the player does not get there, or if it is no good there, it
 *  trains where the story is, as before.
 *
 *  Experimental: the places come from the lists of wild Pokemon and a simulation, and the trips are
 *  tried in a made-up game only, not on a console.
 *
 */

#ifndef PokemonAutomation_PokemonSV_StoryTrainingTrip_H
#define PokemonAutomation_PokemonSV_StoryTrainingTrip_H

#include <stddef.h>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "PokemonSV_StoryTraining.h"
#include "PokemonSV_WalkByMap.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

struct AutoStoryStats;


using StoryRide = std::function<void(SingleSwitchProgramEnvironment& env, ProControllerContext& context)>;

//  From one Pokemon Center to another. Both are as in paldea_pokecenters().
struct TrainingTripLeg{
    MapPlace from;
    MapPlace to;
    //  Starts and ends where a flight to them ends. The first one is the ride of the story. The next
    //  one is taken when that failed.
    std::vector<StoryRide> rides;
};

struct TrainingTrip{
    //  Its `pokecenter` is where it trains. From its lowest level on it is better than where the story is.
    StoryTrainingPlace place;
    //  One after the other. Each starts where the player has been: at the Pokemon Center of an earlier
    //  leg, or at one of the story.
    std::vector<TrainingTripLeg> legs;
};

//  The best one first. Empty if there is nothing better than where the story is.
const std::vector<TrainingTrip>& training_trips(size_t checkpoint);


//  Which trip to take, and how to get there.
class TrainingTrips{
public:
    TrainingTrips(SingleSwitchProgramEnvironment& env, ProControllerContext& context, AutoStoryStats& stats);

    //  The best one at this level. Null: where the story is.
    const TrainingTrip* best(size_t checkpoint, int level) const;
    //  The next level at which that changes. 0: none.
    int next_level(size_t checkpoint, int level) const;
    //  Not again in this run.
    void give_up(const TrainingTrip& trip);

    //  The player stands at the Pokemon Center `story`, and a save is there. Makes sure that the
    //  player can fly to the one of this trip, and comes back. It saves there after each ride.
    //  Throws an OperationFailedException if something went wrong: after a reset, another try can help.
    void open(const TrainingTrip& trip, const MapPlace& story);

    //  Whether open() threw.
    bool is_on_the_way() const{ return m_on_the_way != nullptr; }
    //  After the reset. It gives the trip up after some tries of the same ride.
    void failed();

private:
    void heal(const MapPlace& pokecenter, const MapPlace& here);

private:
    SingleSwitchProgramEnvironment& m_env;
    ProControllerContext& m_context;
    AutoStoryStats& m_stats;

    std::map<std::string, bool> m_given_up;     //  By the name of the place.
    const TrainingTrip* m_on_the_way = nullptr;
    size_t m_failed = 0;                        //  In a row, without a ride that went well.
};


//  For a ride of the story. With the starter, the training can have been at its end already: then this
//  flies there and returns true. `here`: the Pokemon Center where the player stands.
bool fly_if_been_there(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, const AutoStoryStats& stats,
    const MapPlace& here, const MapPlace& pokecenter
);


void add_tests_StoryTrainingTrip(UnitTestDatabase& database);


}
}
}
#endif
