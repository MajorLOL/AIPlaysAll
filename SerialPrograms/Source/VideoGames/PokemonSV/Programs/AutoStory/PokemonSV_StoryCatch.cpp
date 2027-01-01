/*  Story Catch
 *
 *  AIPlaysAll's own.
 *
 */

#include <algorithm>
#include <memory>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.h"
#include "AIPlaysAll/AIPlaysAll_StoryProgress.h"
#include "PokemonSV_AutoStoryTools.h"
#include "PokemonSV_PaldeaMap.h"
#include "PokemonSV_StoryTraining.h"
#include "PokemonSV_StoryCatch.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


namespace{

//  The wild ones around the ponds are level 4 to 12.
const int LEVEL_FOR_PONDS = 15;
//  The base of Team Star (Fighting). Both Pokemon live around the Pokemon Center there.
const size_t CHECKPOINT_NORTH = 80;
const size_t FULL_PARTY = 6;
//  So many trips in a row without a catch: then not again in this run.
const size_t MAX_TRIPS_WITHOUT_CATCH = 2;


//  From the Pokemon Center of Los Platos between the cliffs to the ponds, and past the places where
//  8 of the 14 Flamigo of level 4 to 8 stand. The places are from the map of Serebii, see CREDITS.md.
struct PondsRoute{
    std::vector<MapPlace> points;
    size_t careful_from;    //  From this point on, throw balls.
};
const PondsRoute& ponds_route(){
    static const PondsRoute route{
        {
            los_platos_pokecenter(),
            paldea_place(2476, 4401),   //  On the road.
            paldea_place(2505, 4408),
            paldea_place(2514, 4422),
            paldea_place(2532, 4424),   //  Off the road, between two cliffs.
            paldea_place(2549, 4441),
            paldea_place(2600, 4434),
            paldea_place(2650, 4455),
            paldea_place(2704, 4471),
            paldea_place(2745, 4475),   //  The meadow before the first pond.
            paldea_place(2808, 4494),   //  Flamigo.
            paldea_place(2817, 4522),   //  Around the end of a cliff.
            paldea_place(2847, 4526),   //  Flamigo.
            paldea_place(2868, 4511),
            paldea_place(2896, 4501),   //  Two of them.
            paldea_place(2866, 4513),
            paldea_place(2866, 4552),
            paldea_place(2896, 4588),
            paldea_place(2913, 4603),   //  Flamigo.
            paldea_place(2927, 4607),
            paldea_place(2939, 4599),   //  Between the water and a ruin.
            paldea_place(2954, 4594),   //  Three of them.
        },
        10
    };
    return route;
}

}


StoryTrip story_trip(size_t checkpoint, const StoryParty& party, int level){
    if (party.size == 0 || party.size >= FULL_PARTY || party.names.empty()){
        //  Without a name that can be read, it is not known whether they are there already.
        return StoryTrip::NONE;
    }
    if (checkpoint == CHECKPOINT_NORTH){
        return party.has("hawlucha") || party.has("scyther") ? StoryTrip::NONE : StoryTrip::NORTH;
    }
    return party.has("flamigo") || level < LEVEL_FOR_PONDS ? StoryTrip::NONE : StoryTrip::PONDS;
}


StoryCatcher::StoryCatcher(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    AutoStoryStats& stats, EventNotificationOption& notif_status_update,
    Language language
)
    : m_env(env)
    , m_context(context)
    , m_stats(stats)
    , m_notif_status_update(notif_status_update)
    , m_language(language)
{}

void StoryCatcher::failed(){
    m_on_trip = false;
    count_trip(false);
}
void StoryCatcher::count_trip(bool caught){
    m_without_catch = caught ? 0 : m_without_catch + 1;
    if (m_out_of_balls){
        m_env.log("There are no Poke Balls left. The story goes on without catching more.", COLOR_ORANGE);
    }else if (m_without_catch >= MAX_TRIPS_WITHOUT_CATCH){
        m_env.log("No luck with catching. The story goes on without, in this run.", COLOR_ORANGE);
    }
}

bool StoryCatcher::go(size_t checkpoint, std::optional<int> level){
    m_on_trip = false;
    if (m_language == Language::None || m_out_of_balls || m_without_catch >= MAX_TRIPS_WITHOUT_CATCH || !level){
        return false;
    }
    //  Not worth a look at the menu.
    if (checkpoint != CHECKPOINT_NORTH && *level < LEVEL_FOR_PONDS){
        return false;
    }
    const std::optional<StoryParty> party = read_party(m_env.program_info(), m_env.console, m_context, m_language);
    if (!party){
        return false;
    }
    std::string names;
    for (const std::string& name : party->names){
        names += (names.empty() ? "" : ", ") + name;
    }
    m_env.log("In the party: " + (names.empty() ? std::string("no name that can be read") : names) + ".");

    const StoryTrip trip = story_trip(checkpoint, *party, *level);
    if (trip == StoryTrip::NONE || (trip == StoryTrip::PONDS && m_has_flamigo)){
        return false;
    }
    m_on_trip = true;
    const bool went = trip == StoryTrip::PONDS
        ? trip_to_ponds(party->has("lechonk") || party->has("oinkologne"))
        : trip_in_north(checkpoint);
    m_on_trip = false;
    AIPlaysAll::story_progress_note("");
    return went;
}

bool StoryCatcher::trip_to_ponds(bool has_lechonk){
    //  Where to fly back to. The story goes on at exactly this Pokemon Center.
    const std::optional<MapPlace> start = locate_player(m_env.program_info(), m_env.console, m_context, {});
    if (!start){
        m_env.log("The map does not show at which Pokecenter the player is. No trip to the ponds.", COLOR_ORANGE);
        count_trip(false);
        return false;
    }
    MapPlace home = paldea_pokecenters().front();
    for (const MapPlace& pokecenter : paldea_pokecenters()){
        if (paldea_distance(*start, pokecenter) < paldea_distance(*start, home)){
            home = pokecenter;
        }
    }
    m_env.log("Going to the ponds east of Los Platos for a Flamigo, as speedrunners do.", COLOR_BLUE);

    struct Trip{
        PaldeaGuess here;       //  Where the player is, about.
        MapPlace desk;          //  The Pokemon Center where it heals.
        bool other_desk = false;
        std::optional<PaldeaWalk> walk;
    };
    auto trip = std::make_shared<Trip>();
    trip->here = {home, 40};
    trip->desk = home;
    for (const StoryTrainingPlace& known : story_training_places()){
        if (known.story_pokecenter && known.pokecenter && paldea_distance(*known.story_pokecenter, home) < 1){
            trip->desk = *known.pokecenter;
        }
    }

    StoryTrainingWalk to_the_ponds;
    to_the_ponds.goes_on = true;
    to_the_ponds.go_to_start = [trip](SingleSwitchProgramEnvironment& env, ProControllerContext& context){
        if (!trip->walk){
            if (paldea_distance(*trip->here.place, los_platos_pokecenter()) > 1){
                fly_to_pokecenter_at(env.program_info(), env.console, context, los_platos_pokecenter(), trip->here);
            }
            trip->here = {los_platos_pokecenter(), 40};
            trip->walk.emplace(ponds_route().points, ponds_route().careful_from);
        }
        trip->walk->go_on(
            env.program_info(), env.console, context,
            [](ProControllerContext& context, Milliseconds duration){
                const Milliseconds STRIDE(1600);
                for (; duration > Milliseconds(0); duration -= STRIDE){
                    throw_ball_and_walk(context, std::min(duration, STRIDE));
                }
            }
        );
    };

    StoryTrainingPlace place;
    place.name = "the ponds east of Los Platos";
    place.checkpoint = 0;
    place.lowest_level = 1;
    place.highest_level = 100;
    place.go_there = [trip, home](SingleSwitchProgramEnvironment& env, ProControllerContext& context, bool to_story){
        if (trip->walk){
            //  Maybe in the middle of a step.
            trip->here = {trip->walk->expected(), 300};
        }
        const MapPlace target = to_story ? home : trip->desk;
        fly_to_pokecenter_with_retries(env.program_info(), env.console, context, target, trip->here);
        trip->here = {target, 40};
        trip->walk.reset();
    };
    place.go_to_other_desk = [trip, home]{
        if (trip->other_desk){
            return false;
        }
        trip->other_desk = true;
        trip->desk = paldea_distance(trip->desk, los_platos_pokecenter()) > 1 ? los_platos_pokecenter() : next_pokecenter(home);
        return true;
    };
    place.walks.emplace_back(std::move(to_the_ponds));

    StoryTrainingSettings settings;
    settings.language = m_language;
    settings.notif_status_update = &m_notif_status_update;
    settings.balls_per_battle = 10;
    settings.battles_per_round = 25;
    settings.rounds_without_catch = 1;
    StoryWanted wanted{{"flamigo"}, {}};
    if (!has_lechonk){
        wanted.also.emplace_back("lechonk");
    }
    const std::vector<std::string> caught = catch_wanted(m_env, m_context, m_stats, wanted, place, settings, m_out_of_balls);
    m_has_flamigo = std::find(caught.begin(), caught.end(), "flamigo") != caught.end();
    count_trip(m_has_flamigo);
    return true;
}

bool StoryCatcher::trip_in_north(size_t checkpoint){
    const StoryTrainingPlace* place = story_catching_place(checkpoint);
    if (place == nullptr){
        return false;
    }
    m_env.log("Looking for a Hawlucha or a Scyther around the Pokecenter of " + place->name + ", as speedrunners do.", COLOR_BLUE);
    StoryTrainingSettings settings;
    settings.language = m_language;
    settings.notif_status_update = &m_notif_status_update;
    settings.balls_per_battle = 10;
    settings.rounds_without_catch = 5;
    const StoryWanted wanted{{"hawlucha", "scyther"}, {}};
    const std::vector<std::string> caught = catch_wanted(m_env, m_context, m_stats, wanted, *place, settings, m_out_of_balls);
    count_trip(!caught.empty());
    return true;
}



namespace{

class Test_StoryTrip : public UnitTest{
public:
    Test_StoryTrip() : UnitTest("PokemonSV::AutoStory - when to catch the Pokemon of the speedrunners") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        struct Case{
            size_t checkpoint;
            StoryParty party;
            int level;
            StoryTrip expected;
        };
        const std::vector<Case> cases{
            {23, {1, {"crocalor"}}, 17, StoryTrip::PONDS},
            {23, {1, {"fuecoco"}}, 14, StoryTrip::NONE},
            {33, {3, {"crocalor", "maschiff"}}, 30, StoryTrip::PONDS},
            {33, {4, {"crocalor", "flamigo"}}, 30, StoryTrip::NONE},
            {33, {6, {"crocalor"}}, 30, StoryTrip::NONE},
            {33, {2, {}}, 30, StoryTrip::NONE},
            {80, {4, {"skeledirge", "flamigo"}}, 70, StoryTrip::NORTH},
            {80, {4, {"skeledirge"}}, 70, StoryTrip::NORTH},
            {80, {5, {"skeledirge", "scyther"}}, 70, StoryTrip::NONE},
            {80, {6, {"skeledirge"}}, 70, StoryTrip::NONE},
        };
        for (size_t c = 0; c < cases.size(); c++){
            if (story_trip(cases[c].checkpoint, cases[c].party, cases[c].level) != cases[c].expected){
                return "Case " + std::to_string(c);
            }
        }
        return true;
    }
};

//  A typing error in the route would lead into a cliff, or far away.
class Test_PondsRoute : public UnitTest{
public:
    Test_PondsRoute() : UnitTest("PokemonSV::AutoStory - the way to the Flamigo ponds") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const PondsRoute& route = ponds_route();
        if (paldea_distance(route.points.front(), los_platos_pokecenter()) > 1 || route.careful_from >= route.points.size()){
            return "The start of the route.";
        }
        double length = 0;
        for (size_t c = 1; c < route.points.size(); c++){
            const double part = paldea_distance(route.points[c - 1], route.points[c]);
            if (part < 12 || part > 75){
                return "Point " + std::to_string(c) + " is " + std::to_string(part) + " meters from the one before it.";
            }
            length += part;
        }
        if (length < 550 || length > 850){
            return "The route is " + std::to_string(length) + " meters long.";
        }
        //  In sight of the map at Los Platos from everywhere, so it is known where the player is.
        for (const MapPlace& point : route.points){
            if (paldea_distance(point, los_platos_pokecenter()) > 560){
                return "Too far from Los Platos.";
            }
        }
        return true;
    }
};

}

void add_tests_StoryCatch(UnitTestDatabase& database){
    database.add<Test_StoryTrip>();
    database.add<Test_PondsRoute>();
}


}
}
}
