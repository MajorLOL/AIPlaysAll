/*  Story Training Trip
 *
 *  AIPlaysAll's own.
 *
 */

#include <algorithm>
#include <optional>
#include <utility>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Exceptions/UnexpectedBattleException.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_MenuNavigation.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_SaveGame.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.h"
#include "VideoGames/PokemonSV/Programs/Farming/PokemonSV_MaterialFarmerTools.h"
#include "AIPlaysAll/AIPlaysAll_StoryProgress.h"
#include "PokemonSV_AutoStoryTools.h"
#include "PokemonSV_AutoStory_Segment_25.h"
#include "PokemonSV_AutoStory_Segment_27.h"
#include "PokemonSV_AutoStory_Segment_28.h"
#include "PokemonSV_AutoStory_Segment_29.h"
#include "PokemonSV_AutoStory_Segment_30.h"
#include "PokemonSV_PaldeaMap.h"
#include "PokemonSV_StoryLead.h"
#include "PokemonSV_StoryRide.h"
#include "PokemonSV_StoryTrainingTrip.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


namespace{

//  A ride takes 5 to 15 minutes, and the training some hours more without it.
const size_t MAX_TRIES_PER_RIDE = 3;

StoryTrainingPlace make_place(
    std::string name, size_t checkpoint, int lowest_level,
    const MapPlace& pokecenter, StoryTrainingWalk walk, bool open_country
){
    StoryTrainingPlace place;
    place.name = std::move(name);
    place.checkpoint = checkpoint;
    place.lowest_level = lowest_level;
    place.highest_level = 100;
    place.walks = {std::move(walk)};
    place.open_country = open_country;
    place.pokecenter = pokecenter;
    return place;
}

//  Wild Pokemon of level 29 to 35. From level 37 on the starter has evolved, and loses to none of them.
TrainingTrip to_medali(size_t checkpoint){
    return {
        make_place("Medali (West)", checkpoint, 37, medali_west_pokecenter(), {{{2.36, 12}}, nullptr}, true),
        {
            {porto_marinada_pokecenter(), medali_west_pokecenter(), {
                move_from_porto_marinada_to_medali,
                [](SingleSwitchProgramEnvironment& env, ProControllerContext& context){
                    ride_to_medali_by_map(env.program_info(), env.console, context);
                },
            }},
        }
    };
}

//  Level 47 to 52, with many Blissey and Chansey close to the Pokemon Center.
TrainingTrip to_north_province_area_one(size_t checkpoint){
    return {
        make_place("North Province (Area One)", checkpoint, 48, north_province_area_one_pokecenter(), {{{5.93, 12}}, nullptr}, true),
        {
            {glaseado_mountain_pokecenter(), montenevera_pokecenter(), {move_from_glaseado_mountain_to_montenevera}},
            {montenevera_pokecenter(), glaseado_gym_pokecenter(), {move_from_montenevera_to_glaseado_gym}},
            {glaseado_gym_pokecenter(), north_province_area_one_pokecenter(), {
                [](SingleSwitchProgramEnvironment& env, ProControllerContext& context){
                    leave_glaseado_gym_pokecenter(env, context);
                    move_from_glaseado_gym_to_north_province_area_one(env, context);
                },
            }},
        }
    };
}

//  Where the story trains it next.
TrainingTrip to_north_province_area_three(size_t checkpoint){
    StoryTrainingWalk walk;
    if (const StoryTrainingPlace* place = story_training_place(68)){
        walk = place->walks.front();
    }
    return {
        make_place("North Province (Area Three)", checkpoint, 48, north_province_area_three_pokecenter(), std::move(walk), false),
        {
            {glaseado_mountain_pokecenter(), north_province_area_three_pokecenter(), {move_from_glaseado_mountain_to_north_province_area_three}},
        }
    };
}

}

namespace{

//  True if the player has been there before, and then it stands there now. `here`: the Pokemon Center
//  where it was.
bool fly_if_open(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    const MapPlace& pokecenter, const MapPlace& here
){
    if (!try_to_fly_to_pokecenter_at(env.program_info(), env.console, context, pokecenter, {here, 80})){
        press_Bs_to_back_to_overworld(env.program_info(), env.console, context);
        return false;
    }
    //  At another one, all that comes after this would go wrong.
    const std::optional<MapPlace> landed = locate_after_flight(env.program_info(), env.console, context, {pokecenter, 700});
    if (!landed || paldea_distance(*landed, pokecenter) > 40){
        fly_to_pokecenter_with_retries(env.program_info(), env.console, context, pokecenter, {pokecenter, 700});
    }
    return true;
}

}


const std::vector<TrainingTrip>& training_trips(size_t checkpoint){
    static const std::map<size_t, std::vector<TrainingTrip>> TRIPS{
        //  At Porto Marinada. Before that the starter trains for the last evolution there.
        {39, {to_medali(39)}},
        //  At Levincia.
        {54, {to_medali(54)}},
        //  At Glaseado Mountain.
        {64, {to_north_province_area_one(64), to_north_province_area_three(64)}},
        //  At North Province (Area Three).
        {68, {to_north_province_area_one(68)}},
    };
    static const std::vector<TrainingTrip> NONE;
    auto iter = TRIPS.find(checkpoint);
    return iter == TRIPS.end() ? NONE : iter->second;
}


TrainingTrips::TrainingTrips(SingleSwitchProgramEnvironment& env, ProControllerContext& context, AutoStoryStats& stats)
    : m_env(env)
    , m_context(context)
    , m_stats(stats)
{}

const TrainingTrip* TrainingTrips::best(size_t checkpoint, int level) const{
    for (const TrainingTrip& trip : training_trips(checkpoint)){
        if (level >= trip.place.lowest_level && !m_given_up.contains(trip.place.name)){
            return &trip;
        }
    }
    return nullptr;
}
int TrainingTrips::next_level(size_t checkpoint, int level) const{
    for (int next = level + 1; next <= 100; next++){
        if (best(checkpoint, next) != best(checkpoint, level)){
            return next;
        }
    }
    return 0;
}
void TrainingTrips::give_up(const TrainingTrip& trip){
    m_env.log("No more training at " + trip.place.name + " in this run.", COLOR_ORANGE);
    m_given_up[trip.place.name] = true;
}

void TrainingTrips::failed(){
    if (m_on_the_way == nullptr){
        return;
    }
    m_failed++;
    if (m_failed >= MAX_TRIES_PER_RIDE){
        m_env.log("The player does not get to " + m_on_the_way->place.name + ".", COLOR_ORANGE);
        give_up(*m_on_the_way);
        m_failed = 0;
    }
    m_on_the_way = nullptr;
}

void TrainingTrips::heal(const MapPlace& here){
    try{
        heal_at_pokecenter(m_env.program_info(), m_env.console, m_context);
    }catch (UnexpectedBattleException&){
        throw;
    }catch (OperationFailedException& e){
        m_env.log("Healing before the ride failed. " + e.message(), COLOR_ORANGE);
        press_Bs_to_back_to_overworld(m_env.program_info(), m_env.console, m_context);
    }
    //  Back from the desk, and then to where the ride starts.
    pbf_move_left_joystick(m_context, {0, -1}, 800ms, 400ms);
    m_context.wait_for_all_requests();
    fly_to_pokecenter_with_retries(m_env.program_info(), m_env.console, m_context, here, {here, 80});
}

void TrainingTrips::open(const TrainingTrip& trip, const MapPlace& story){
    m_on_the_way = &trip;
    AIPlaysAll::story_progress_note("On the way to " + trip.place.name + ", where it trains faster");

    if (fly_if_open(m_env, m_context, *trip.place.pokecenter, story)){
        fly_to_pokecenter_with_retries(m_env.program_info(), m_env.console, m_context, story, {*trip.place.pokecenter, 80});
        m_on_the_way = nullptr;
        m_failed = 0;
        return;
    }

    m_env.log("The player has not been at " + trip.place.name + " yet. Riding there.", COLOR_BLUE);
    //  From the back: most of the way can be open already.
    size_t first = trip.legs.size() - 1;
    while (first > 0 && !fly_if_open(m_env, m_context, trip.legs[first].from, story)){
        first--;
    }
    MapPlace here = first > 0 ? trip.legs[first].from : story;
    for (size_t c = first; c < trip.legs.size(); c++){
        const TrainingTripLeg& leg = trip.legs[c];
        fly_to_pokecenter_with_retries(m_env.program_info(), m_env.console, m_context, leg.from, {here, 80});
        heal(leg.from);

        m_env.log(
            "Ride " + std::to_string(c + 1) + " of " + std::to_string(trip.legs.size()) + " to " + trip.place.name +
            ", try " + std::to_string(m_failed + 1) + ".",
            COLOR_BLUE
        );
        leg.rides[m_failed % leg.rides.size()](m_env, m_context);

        const std::optional<MapPlace> landed = locate_player(m_env.program_info(), m_env.console, m_context, {leg.to, 200});
        if (!landed || paldea_distance(*landed, leg.to) > 40){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "TrainingTrips::open(): The player is not at the Pokecenter after the ride.",
                m_env.console
            );
        }

        //  Saved there, a story that goes on would start at the wrong place.
        fly_to_pokecenter_with_retries(m_env.program_info(), m_env.console, m_context, story, {leg.to, 80});
        save_game_from_overworld(m_env.program_info(), m_env.console, m_context);
        m_env.log("The player can fly there from now on. Saved.", COLOR_BLUE);
        here = story;
        m_failed = 0;
    }
    m_on_the_way = nullptr;
}


bool fly_if_been_there(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, const AutoStoryStats& stats,
    const MapPlace& here, const MapPlace& pokecenter
){
    if (stats.m_team.lead == StoryLead::GARDEVOIR){
        return false;
    }
    try{
        if (fly_if_open(env, context, pokecenter, here)){
            env.log("The player has been there already, so there is no need to ride.", COLOR_BLUE);
            return true;
        }
        return false;
    }catch (UnexpectedBattleException&){
        throw;
    }catch (OperationFailedException& e){
        env.log("Flying there failed, so the player rides. " + e.message(), COLOR_ORANGE);
    }
    press_Bs_to_back_to_overworld(env.program_info(), env.console, context);
    return false;
}


//
//  Tests
//

namespace{

class Test_TrainingTrips : public UnitTest{
public:
    Test_TrainingTrips() : UnitTest("PokemonSV::StoryTrainingTrip - better places to train") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        auto is_pokecenter = [](const MapPlace& place){
            return paldea_distance(place, closest_pokecenter(place)) < 1;
        };
        size_t trips = 0;
        for (size_t checkpoint = 0; checkpoint < 120; checkpoint++){
            const StoryTrainingPlace* story = story_training_place(checkpoint);
            for (const TrainingTrip& trip : training_trips(checkpoint)){
                trips++;
                const StoryTrainingPlace& place = trip.place;
                if (story == nullptr || story->story_pokecenter){
                    return place.name + ": the story does not train there.";
                }
                if (place.checkpoint != checkpoint || place.lowest_level <= 36 || place.highest_level < place.lowest_level){
                    return place.name + ": for which levels.";
                }
                if (place.walks.empty() || (place.walks[0].legs.empty() && !place.walks[0].go_to_start)){
                    return place.name + ": no way to walk.";
                }
                if (trip.legs.empty() || !place.pokecenter || !is_pokecenter(*place.pokecenter)){
                    return place.name + ": no Pokemon Center.";
                }
                if (paldea_distance(trip.legs.back().to, *place.pokecenter) > 1){
                    return place.name + ": the rides do not end there.";
                }
                for (size_t c = 0; c < trip.legs.size(); c++){
                    const TrainingTripLeg& leg = trip.legs[c];
                    if (leg.rides.empty() || !is_pokecenter(leg.from) || !is_pokecenter(leg.to)){
                        return place.name + ": ride " + std::to_string(c + 1) + ".";
                    }
                    if (c > 0 && paldea_distance(trip.legs[c - 1].to, leg.from) > 1){
                        return place.name + ": ride " + std::to_string(c + 1) + " starts where the player has not been.";
                    }
                }
            }
        }
        if (trips != 5){
            return "There are " + std::to_string(trips) + " trips.";
        }
        return true;
    }
};

class Test_RouteToMedali : public UnitTest{
public:
    Test_RouteToMedali() : UnitTest("PokemonSV::StoryTrainingTrip - the ride to Medali along the map") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const std::vector<MapPlace>& route = route_from_porto_marinada_to_medali();
        if (paldea_distance(route.front(), porto_marinada_pokecenter()) > 1){
            return "It does not start at Porto Marinada.";
        }
        const double rest = paldea_distance(route.back(), medali_west_pokecenter());
        if (rest < 15 || rest > 40){
            return "It does not end next to Medali.";
        }
        //  In meters, from the map: cliffs and water as circles.
        struct Obstacle{
            std::string name;
            double x, z, radius;
        };
        const std::vector<Obstacle> OBSTACLES{
            {"the cliff north of Porto Marinada", 690, 2325, 8},
            {"the cliff south of Porto Marinada", 640, 2371, 8},
            {"the cliff at the sea", 750, 2270, 20},
            {"the cliff south of the road", 890, 2255, 25},
            {"the hill south of the road", 1040, 2200, 50},
            {"the river west of the first bridge", 1120, 2083, 25},
            {"the river east of the first bridge", 1225, 2090, 25},
            {"the hill between the bridges", 1310, 2040, 35},
            {"the river south of the second bridge", 1560, 2025, 25},
            {"the river north of the second bridge", 1640, 1958, 18},
            {"the cliffs in the south", 1700, 2085, 20},
            {"the cliff west of the road", 1770, 2150, 15},
            {"the trees at Medali", 1840, 2280, 18},
        };
        for (size_t c = 1; c < route.size(); c++){
            const double length = paldea_distance(route[c - 1], route[c]);
            if (length > 130){
                return "Leg " + std::to_string(c) + " is too long.";
            }
            for (double part = 0; part <= 1; part += 0.02){
                const MapPlace place{
                    route[c - 1].x + part * (route[c].x - route[c - 1].x),
                    route[c - 1].y + part * (route[c].y - route[c - 1].y)
                };
                for (const Obstacle& obstacle : OBSTACLES){
                    if (paldea_distance(place, paldea_place(obstacle.x, obstacle.z)) < obstacle.radius){
                        return "Leg " + std::to_string(c) + " leads through " + obstacle.name + ".";
                    }
                }
            }
        }
        return true;
    }
};

}

void add_tests_StoryTrainingTrip(UnitTestDatabase& database){
    database.add<Test_TrainingTrips>();
    database.add<Test_RouteToMedali>();
}


}
}
}
