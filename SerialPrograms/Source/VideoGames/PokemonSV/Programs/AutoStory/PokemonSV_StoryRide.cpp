/*  Story Ride
 *
 *  AIPlaysAll's own.
 *
 */

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Exceptions/UnexpectedBattleException.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "VideoGames/PokemonSV/Inference/Battles/PokemonSV_NormalBattleMenus.h"
#include "VideoGames/PokemonSV/Inference/Dialogs/PokemonSV_DialogDetector.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_DirectionDetector.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_NoMinimapDetector.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_OverworldDetector.h"
#include "VideoGames/PokemonSV/Programs/Battles/PokemonSV_Battles.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_MenuNavigation.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.h"
#include "PokemonSV_AutoStoryRun.h"
#include "PokemonSV_AutoStoryTools.h"
#include "PokemonSV_PaldeaMap.h"
#include "PokemonSV_StoryRide.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


namespace{

//  The lead of a run from a new game is about as strong as the wild Pokemon on the way.
const size_t BATTLES_PER_HEAL = 1;
//  The road to Medali had one about every 60 meters, and is 2 kilometers long.
const size_t MAX_BATTLES = 60;
const size_t MAX_DIALOGS = 5;

//  How often the player is looked at, to see if it stands still.
const Milliseconds STILL_INTERVAL(1000);
//  The player got ahead for a while before it stood still again.
const Milliseconds FREE_RIDE(8000);
//  Aside, and a little back: along a round rock, straight aside leads against it again.
const double ASIDE = 1.75;

//  The stick is let go as soon as a battle or a dialog begins. Otherwise it moves the cursor of the
//  battle menu.
void ride_to(
    VideoStream& stream, ProControllerContext& context,
    const JoystickPosition& direction, Milliseconds duration
){
    NoMinimapWatcher no_minimap(stream.logger(), COLOR_RED, Milliseconds(250));
    context.wait_for_all_requests();
    const int ret = run_until<ProControllerContext>(
        stream, context,
        [&](ProControllerContext& context){
            pbf_move_left_joystick(context, direction, duration, 160ms);
        },
        {no_minimap}
    );
    if (ret != 0){
        return;
    }
    stream.log("The minimap is gone. Waiting for a battle or a dialog.");
    OverworldWatcher overworld(stream.logger(), COLOR_CYAN);
    context.wait_for_all_requests();
    wait_until(stream, context, std::chrono::seconds(60), {overworld});
}

void heal_on_the_way(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
    try{
        //  A wild Pokemon can come up as soon as the menu is closed.
        NormalBattleMenuWatcher battle(COLOR_BLUE);
        const int ret = run_until<ProControllerContext>(
            stream, context,
            [&](ProControllerContext& context){
                auto_heal_from_menu_or_overworld(info, stream, context, 0, true);
            },
            {battle}
        );
        if (ret != 0){
            return;
        }
        stream.log("A wild battle began while the lead was healed.");
    }catch (OperationFailedException& e){
        stream.log("The lead could not be healed on the way. " + e.message(), COLOR_RED);
    }
    back_to_overworld_to_save(info, stream, context);
}

//  Wins the wild battles and clears the dialogs on the way. After one, `go_on` is called again.
//  `expected`: about where the player is.
void ride_with_battles(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    const std::function<bool()>& is_done,
    const std::function<MapPlace()>& expected,
    const std::function<void(ProControllerContext& context)>& go_on,
    const std::function<void(const MapPlace& place)>& on_dialog
){
    size_t battles = 0;
    size_t dialogs = 0;
    while (!is_done()){
        NormalBattleMenuWatcher battle(COLOR_BLUE);
        AdvanceDialogWatcher dialog(COLOR_RED);
        context.wait_for_all_requests();
        int ret = 0;
        try{
            ret = run_until<ProControllerContext>(
                stream, context,
                [&](ProControllerContext& context){ go_on(context); },
                {battle, dialog}
            );
        }catch (UnexpectedBattleException&){}
        context.wait_for(std::chrono::milliseconds(100));

        switch (ret){
        case 0:
            battles++;
            stream.log("A wild battle on the way, number " + std::to_string(battles) + ".");
            run_wild_battle_press_A(stream, context, BattleStopCondition::STOP_OVERWORLD);
            if (battles % BATTLES_PER_HEAL == 0){
                heal_on_the_way(info, stream, context);
            }
            break;
        case 1:{
            dialogs++;
            stream.log("A dialog on the way.");
            mash_button_till_overworld(stream, context, BUTTON_A, 360);
            const std::optional<MapPlace> place = locate_player(info, stream, context, {expected(), 250});
            if (on_dialog){
                on_dialog(place ? *place : expected());
            }
            break;
        }
        default:;
        }
        if (battles > MAX_BATTLES || dialogs > MAX_DIALOGS){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "ride_with_battles(): Too many " + std::string(battles > MAX_BATTLES ? "battles" : "dialogs") + " on the way.",
                stream
            );
        }
    }
}

//  One straight ride, as far as it gets: `to` can be a building. `here`: where the player is, and after
//  the ride where it should be.
void ride_up_to(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    MapPlace& here, const MapPlace& to
){
    bool done = false;
    ride_with_battles(
        info, stream, context,
        [&]{ return done; },
        [&]{ return here; },
        [&](ProControllerContext& context){
            here = locate_player(info, stream, context, {here, 100}).value_or(here);
            try{
                DirectionDetector().change_direction(
                    info, stream, context, std::atan2(here.x - to.x, to.y - here.y)
                );
            }catch (UnexpectedBattleException&){
                throw;
            }catch (OperationFailedException&){
                stream.log("The minimap does not show where north is. Riding straight ahead.", COLOR_ORANGE);
            }
            const double pixels = std::hypot(here.x - to.x, here.y - to.y);
            ride_to(stream, context, {0, +1}, Milliseconds(500 + (int64_t)(pixels / MAP_RIDE_SPEED * 1000)));
            context.wait_for_all_requests();
            here = to;
            done = true;
        },
        nullptr
    );
}

}


//  From next to a Pokecenter to its desk, one of these ways, and a flight to it. That puts the player
//  where the next step starts.
//  Seen on a Switch, in every try: from 22 meters next to it, the map does not let the player fly to it
//  yet.
static void ride_up_to_pokecenter(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    MapPlace here, const MapPlace& pokecenter, const std::vector<std::vector<MapPlace>>& ways
){
    bool flew = false;
    for (size_t c = 0; !flew && c < ways.size(); c++){
        for (const MapPlace& place : ways[c]){
            ride_up_to(info, stream, context, here, place);
        }
        try{
            flew = try_to_fly_to_pokecenter_at(info, stream, context, pokecenter, {here, 100});
        }catch (UnexpectedBattleException&){
            run_wild_battle_press_A(stream, context, BattleStopCondition::STOP_OVERWORLD);
            continue;
        }
        if (!flew){
            stream.log("The map does not let the player fly to the Pokecenter yet.", COLOR_ORANGE);
            press_Bs_to_back_to_overworld(info, stream, context);
        }
    }
    if (!flew){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "ride_up_to_pokecenter(): The map does not let the player fly to the Pokecenter.",
            stream
        );
    }
    const std::optional<MapPlace> landed = locate_after_flight(info, stream, context, {pokecenter, 200});
    if (!landed || paldea_distance(*landed, pokecenter) > 40){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "ride_up_to_pokecenter(): The player is not at the Pokecenter after the flight.",
            stream
        );
    }
}


void ride_by_map(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    const std::vector<MapPlace>& route,
    const std::function<void(const MapPlace& place)>& on_dialog
){
    PaldeaWalk ride(route, 0, MAP_RIDE_SPEED);
    ride_with_battles(
        info, stream, context,
        [&]{ return ride.is_done(); },
        [&]{ return ride.expected(); },
        [&](ProControllerContext& context){
            ride.go_on(
                info, stream, context,
                [&](ProControllerContext& context, Milliseconds duration){
                    ride_to(stream, context, {0, +1}, duration);
                }
            );
        },
        on_dialog
    );
}


const std::vector<MapPlace>& route_from_cascarrafa_to_porto_marinada(){
    static const std::vector<MapPlace> ROUTE{
        paldea_place(1425, 2542),   //  The Pokemon Center.
        paldea_place(1350, 2547),   //  Out of the town to the west. So far the old way went well too,
        paldea_place(1225, 2555),
        paldea_place(1100, 2563),
        paldea_place( 975, 2568),   //  and to here. Straight on is the rock, at (745, 2587).
        paldea_place( 885, 2540),   //  Around the hill in the north,
        paldea_place( 838, 2490),   //  up where the desert goes over into the grass,
        paldea_place( 815, 2450),   //  and along the road.
        paldea_place( 752, 2388),
        paldea_place( 700, 2362),
        paldea_place( 655, 2352),   //  East of the Pokemon Center. West and south of it are cliffs.
    };
    return ROUTE;
}

static const std::vector<std::vector<MapPlace>>& ways_up_to_porto_marinada_pokecenter(){
    static const std::vector<std::vector<MapPlace>> WAYS{
        {paldea_place(627, 2355)},
        //  Past somebody who stands in the way.
        {paldea_place(645, 2347), paldea_place(627, 2351)},
        {paldea_place(645, 2360), paldea_place(627, 2358)},
        {paldea_place(655, 2352), paldea_place(627, 2355)},
    };
    return WAYS;
}

bool is_kofu_near(const MapPlace& place){
    //  He stands between the desert and the Pokemon Center.
    const MapPlace edge = paldea_place(950, 2510);
    return place.x < edge.x && place.y > edge.y;
}

void ride_to_porto_marinada(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
    bool seen_kofu = false;
    const auto on_dialog = [&](const MapPlace& place){
        if (is_kofu_near(place)){
            stream.log("That was Kofu.", COLOR_BLUE);
            seen_kofu = true;
        }else{
            stream.log("That was not Kofu yet.");
        }
    };
    ride_by_map(info, stream, context, route_from_cascarrafa_to_porto_marinada(), on_dialog);
    if (!seen_kofu){
        //  To where the old way saw him, and back.
        stream.log("No dialog with Kofu on the way. Looking for him east of the Pokecenter.", COLOR_ORANGE);
        //  Two rides: one that ends where it starts is over at once.
        const MapPlace last = route_from_cascarrafa_to_porto_marinada().back();
        std::vector<MapPlace> search{last, paldea_place(745, 2355), paldea_place(800, 2485)};
        ride_by_map(info, stream, context, search, on_dialog);
        std::reverse(search.begin(), search.end());
        ride_by_map(info, stream, context, search, on_dialog);
    }
    if (!seen_kofu){
        //  Without him, the next step of the story fails for good.
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "ride_to_porto_marinada(): Kofu is not seen on the way.",
            stream
        );
    }

    const std::vector<MapPlace>& route = route_from_cascarrafa_to_porto_marinada();
    ride_up_to_pokecenter(info, stream, context, route.back(), porto_marinada_pokecenter(), ways_up_to_porto_marinada_pokecenter());
}


const std::vector<MapPlace>& route_from_porto_marinada_to_medali(){
    static const std::vector<MapPlace> ROUTE{
        paldea_place( 627, 2355),   //  The Pokemon Center.
        paldea_place( 655, 2352),   //  South of it and in the north are cliffs.
        paldea_place( 730, 2338),
        paldea_place( 800, 2302),
        paldea_place( 818, 2265),   //  Here the road begins.
        paldea_place( 882, 2198),
        paldea_place( 942, 2147),
        paldea_place(1050, 2123),
        paldea_place(1140, 2121),
        paldea_place(1164, 2112),
        paldea_place(1169, 2090),   //  The first bridge, from here
        paldea_place(1173, 2066),   //  to here.
        paldea_place(1186, 2012),
        paldea_place(1215, 1992),
        paldea_place(1290, 1983),
        paldea_place(1400, 1974),
        paldea_place(1480, 1950),
        paldea_place(1545, 1946),
        paldea_place(1576, 1960),
        paldea_place(1592, 1976),   //  The second one, from here
        paldea_place(1614, 1998),   //  to here.
        paldea_place(1700, 2030),
        paldea_place(1758, 2074),
        paldea_place(1796, 2112),
        paldea_place(1815, 2165),
        paldea_place(1829, 2222),
        paldea_place(1872, 2275),
        paldea_place(1888, 2298),   //  In front of the town.
    };
    return ROUTE;
}

static const std::vector<std::vector<MapPlace>>& ways_up_to_medali_pokecenter(){
    static const std::vector<std::vector<MapPlace>> WAYS{
        {paldea_place(1908, 2324)},
        {paldea_place(1890, 2318), paldea_place(1906, 2327)},
        {paldea_place(1905, 2302), paldea_place(1910, 2322)},
        {paldea_place(1888, 2298), paldea_place(1908, 2324)},
    };
    return WAYS;
}

void ride_to_medali_by_map(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
    get_on_ride(info, stream, context);
    const std::vector<MapPlace>& route = route_from_porto_marinada_to_medali();
    ride_by_map(info, stream, context, route);
    ride_up_to_pokecenter(info, stream, context, route.back(), medali_west_pokecenter(), ways_up_to_medali_pokecenter());
}


StoodStillWatcher::StoodStillWatcher(Milliseconds still_for)
    : VisualInferenceCallback("StoodStillWatcher")
    , m_still_for(still_for)
{}
bool StoodStillWatcher::process_frame(const VideoSnapshot& frame){
    if (!m_before){
        m_before = frame;
        return false;
    }
    const Milliseconds passed = std::chrono::duration_cast<Milliseconds>(frame.timestamp - m_before.timestamp);
    if (passed < STILL_INTERVAL){
        return false;
    }
    //  After a gap, a turn and back can look like standing still.
    const bool still = passed < 3 * STILL_INTERVAL && story_player_stood_still(m_before, frame);
    m_still = still ? m_still + passed : Milliseconds(0);
    m_before = frame;
    return m_still >= m_still_for;
}


void RideAround::go_around(VideoStream& stream, ProControllerContext& context, Milliseconds ridden){
    m_times++;
    if (ridden > FREE_RIDE){
        //  Past the last one. This is another.
        m_detour = StoryTrainingDetour();
    }
    //  A battle can have ended the last one halfway: then it goes on to the same side.
    bool stood_still = m_detour.turn() == 0;
    while (true){
        const bool was_ahead = m_detour.turn() == 0;
        if (was_ahead && !stood_still){
            stream.log("The way ahead is free.");
            return;
        }
        if (m_detour.stepped(stood_still)){
            stream.log(m_detour.text(), COLOR_ORANGE);
            if (m_detour.gave_up()){
                return;
            }
        }
        const double turn = m_detour.turn() == 0 ? 0 : m_detour.turn() > 0 ? ASIDE : -ASIDE;
        context.wait_for_all_requests();
        const VideoSnapshot before = stream.video().snapshot();
        ride_to(
            stream, context, {-std::sin(turn), std::cos(turn)},
            turn == 0 ? Milliseconds(2400) : Milliseconds(1440)
        );
        context.wait_for_all_requests();
        const VideoSnapshot after = stream.video().snapshot();
        stood_still = before && after && story_player_stood_still(before, after);
    }
}


bool was_phone_call(VideoStream& stream, ProControllerContext& context){
    const WallClock start = current_time();
    while (current_time() - start < std::chrono::minutes(3)){
        NormalBattleMenuWatcher battle(COLOR_BLUE);
        AdvanceDialogWatcher dialog(COLOR_RED);
        DialogBoxWatcher black_dialog(COLOR_BLACK, true, Milliseconds(250), DialogType::DIALOG_BLACK);
        OverworldWatcher overworld(stream.logger(), COLOR_CYAN);
        context.wait_for_all_requests();
        int ret = wait_until(
            stream, context, std::chrono::seconds(60),
            {battle, dialog, black_dialog, overworld}
        );
        context.wait_for(std::chrono::milliseconds(100));
        if (ret == 3){
            //  Before the battle with a Titan, the overworld can be there for a moment too.
            NormalBattleMenuWatcher battle_later(COLOR_BLUE);
            DialogBoxWatcher dialog_later(COLOR_RED, true);
            NoMinimapWatcher no_minimap(stream.logger(), COLOR_RED, Milliseconds(250));
            ret = wait_until(
                stream, context, std::chrono::seconds(3),
                {battle_later, dialog_later, no_minimap}
            );
            if (ret < 0){
                stream.log("The dialog was a phone call.");
                return true;
            }
            if (ret > 0){
                continue;
            }
        }
        if (ret == 0){
            return false;
        }
        if (ret < 0){
            break;
        }
        pbf_press_button(context, BUTTON_A, 160ms, 840ms);
    }
    //  The caller looks for the battle, and says what is wrong if there is none.
    return false;
}


namespace{

class Test_RideToPortoMarinada : public UnitTest{
public:
    Test_RideToPortoMarinada() : UnitTest("PokemonSV::StoryRide - the ride to Porto Marinada") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const std::vector<MapPlace>& route = route_from_cascarrafa_to_porto_marinada();
        if (paldea_distance(route.front(), closest_pokecenter(route.front())) > 1){
            return "It does not start at a Pokecenter.";
        }
        const MapPlace porto = porto_marinada_pokecenter();
        if (paldea_distance(route.back(), porto) > 30 || paldea_distance(porto, closest_pokecenter(porto)) > 1){
            return "It does not end next to the Pokecenter.";
        }
        //  Next to it is not enough: from 22 meters, the map did not let the player fly to it.
        struct Leg{
            std::string name;
            MapPlace from, to;
        };
        std::vector<Leg> legs;
        for (size_t c = 1; c < route.size(); c++){
            legs.push_back({"Leg " + std::to_string(c), route[c - 1], route[c]});
        }
        MapPlace here = route.back();
        for (const std::vector<MapPlace>& way : ways_up_to_porto_marinada_pokecenter()){
            for (const MapPlace& place : way){
                legs.push_back({"A leg up to the Pokecenter", here, place});
                here = place;
            }
            if (paldea_distance(here, porto) > 5){
                return "A way does not end at the Pokecenter.";
            }
        }

        //  In meters: hills, cliffs and the rock that stopped the old way, as circles.
        struct Obstacle{
            std::string name;
            double x, z, radius;
        };
        const std::vector<Obstacle> OBSTACLES{
            {"the hill in the north", 1000, 2440, 55},
            {"the west end of the hill in the north", 905, 2455, 40},
            {"the hill in the south", 1200, 2665, 75},
            {"the end of the cliff", 772, 2525, 30},
            {"the rock", 735, 2587, 20},
            {"the cliff south of the Pokecenter", 640, 2371, 10},
            {"the cliff at the sea", 660, 2490, 60},
            {"the Titan", 670, 2674, 90},
        };
        for (const Leg& leg : legs){
            const double length = paldea_distance(leg.from, leg.to);
            //  The map is looked at in between, but a long leg hides where the route leads.
            if (length > 150){
                return leg.name + " is too long.";
            }
            for (double part = 0; part <= 1; part += 0.02){
                const MapPlace place{
                    leg.from.x + part * (leg.to.x - leg.from.x),
                    leg.from.y + part * (leg.to.y - leg.from.y)
                };
                for (const Obstacle& obstacle : OBSTACLES){
                    if (paldea_distance(place, paldea_place(obstacle.x, obstacle.z)) < obstacle.radius){
                        return leg.name + " leads through " + obstacle.name + ".";
                    }
                }
            }
        }
        return true;
    }
};

class Test_KofuOrArven : public UnitTest{
public:
    Test_KofuOrArven() : UnitTest("PokemonSV::StoryRide - Kofu or Arven") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        struct Case{
            double x, z;
            bool kofu;
            std::string name;
        };
        const std::vector<Case> CASES{
            {745, 2355, true, "where the old way saw Kofu"},
            {800, 2485, true, "on the way to there"},
            {655, 2352, true, "at the Pokecenter"},
            {748, 2587, false, "at the rock"},
            {670, 2674, false, "near the Titan"},
            {1100, 2563, false, "in the desert"},
            {1350, 2400, false, "in the north of the desert"},
        };
        for (const Case& c : CASES){
            if (is_kofu_near(paldea_place(c.x, c.z)) != c.kofu){
                return "Wrong " + c.name + ".";
            }
        }
        return true;
    }
};

class Test_StoodStillWatcher : public UnitTest{
public:
    Test_StoodStillWatcher() : UnitTest("PokemonSV::StoryRide - a ride notices that the player stands still") {}

    //  One picture per half second. 0 to 9: where the player is, -1: the map is open.
    //  Returns how many pictures it took, 0 if it never stopped the ride.
    static size_t stopped_at(const std::vector<int>& places){
        StoodStillWatcher watcher;
        const WallClock start = current_time();
        for (size_t c = 0; c < places.size(); c++){
            ImageRGB32 image(960, 540);
            for (size_t y = 0; y < image.height(); y++){
                for (size_t x = 0; x < image.width(); x++){
                    //  Blocks with colors of their own, that move along with the player.
                    const uint32_t block = (uint32_t)((x / 24) * 31 + ((y + 30 * (size_t)std::max(places[c], 0)) / 24) * 17);
                    image.pixel(x, y) = places[c] < 0 ? 0xffc0c0c0 : 0xff000000 | (block * 2654435761u >> 8);
                }
            }
            if (watcher.process_frame(VideoSnapshot(std::move(image), start + Milliseconds(500 * (int64_t)c)))){
                return c + 1;
            }
        }
        return 0;
    }

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        if (stopped_at({0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 0, 1, 2, 3, 4, 5}) != 0){
            return "It stops a player that gets ahead.";
        }
        //  Four seconds on the same place.
        const size_t still = stopped_at({0, 1, 2, 3, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4});
        if (still < 13 || still > 15){
            return "It stops at picture " + std::to_string(still) + ".";
        }
        //  Three seconds, and then on.
        if (stopped_at({0, 1, 2, 2, 2, 2, 2, 2, 2, 3, 4, 5, 6, 7, 7, 7, 7, 7}) != 0){
            return "It does not wait long enough.";
        }
        return true;
    }
};

}


void add_tests_StoryRide(UnitTestDatabase& database){
    database.add<Test_StoodStillWatcher>();
    database.add<Test_RideToPortoMarinada>();
    database.add<Test_KofuOrArven>();
}


}
}
}
