/*  PokemonSwSh AutoStory: ways with scenes that nobody counted
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Pokemon/AutoStory/Data/Pokemon_StoryCheckpointJson.h"
#include "PokemonSwSh_AutoStoryJourney.h"
#include "PokemonSwSh_AutoStoryMenus.h"
#include "PokemonSwSh_AutoStoryPlaces.h"
#include "PokemonSwSh_AutoStoryWalks.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;


namespace{

//  For the scenes and the battles in one go.
constexpr Milliseconds SCENES = 40min;

//  Trying on does not help, or the player cannot walk.
bool is_final(const StoryFailure& failure){
    return failure.repeats || failure.code == "battle_lost" || failure.code == "battle_not_won" || failure.code == "mash_timeout";
}

StoryFailure skip_to(const std::string& to, std::string why){
    return StoryFailure{.code = "skipped", .detail = std::move(why), .resume_at_action = to};
}

std::vector<std::string> read_places(const JsonObject& args){
    std::vector<std::string> ret;
    for (const JsonValue& place : args.get_array_throw("places")){
        ret.emplace_back(place.to_string_throw());
    }
    if (ret.empty()){
        throw ParseException("a way to a place needs its name");
    }
    return ret;
}


//  Whether the player is in one of the places.
class Arrival{
public:
    enum class There{
        YES,
        NO,
        //  Nothing tells.
        UNCLEAR,
    };

    Arrival(SwShStoryBackend& backend, const std::vector<std::string>& places, const StoryGuide& guide)
        : m_backend(backend)
        , m_places(places)
        , m_guide(guide)
    {}

    //  Before the first step.
    bool is_there_already(){
        if (surely()){
            return true;
        }
        m_goal = look_at_story_goal(m_backend);
        return false;
    }
    bool surely() const{
        return by_place() == There::YES;
    }
    There by_place() const{
        const std::string read = m_guide.place();
        bool other = true;
        for (const std::string& place : m_places){
            const StoryPlaceMatch match = match_story_place(read, place);
            if (match == StoryPlaceMatch::SAME){
                //  So the last door was the right one.
                m_backend.last_door = {};
                return There::YES;
            }
            other = other && match == StoryPlaceMatch::OTHER;
        }
        return other ? There::NO : There::UNCLEAR;
    }
    There behind_door() const{
        const There ret = by_place();
        return ret == There::UNCLEAR ? by_place() : ret;
    }
    //  After a scene. Where the place cannot be read, the goal in the X menu tells.
    There after_scene() const{
        There ret = There::UNCLEAR;
        //  The next scene can start just then, and hide both.
        for (size_t looks = 0; looks < 2 && ret == There::UNCLEAR; looks++){
            ret = by_place();
            if (ret == There::UNCLEAR){
                switch (look_for_new_story_goal(m_backend, m_goal)){
                case StoryGoalChange::NEW:
                    ret = There::YES;
                    break;
                case StoryGoalChange::SAME:
                    ret = There::NO;
                    break;
                case StoryGoalChange::NOT_SEEN:
                    break;
                }
            }
        }
        if (ret == There::UNCLEAR){
            m_backend.log(std::format(
                "The way to {}: neither the place nor the goal in the menu is seen. Going on until one of them is.", m_places.front()
            ));
        }
        return ret;
    }

private:
    SwShStoryBackend& m_backend;
    const std::vector<std::string>& m_places;
    const StoryGuide& m_guide;
    StoryGoal m_goal;
};

}   //  namespace


StoryGuide story_guide(SwShStoryBackend& backend){
    return StoryGuide{
        .explore = [&](const StoryExplore& explore){ return explore_story(backend, explore); },
        .place = [&]{ return look_at_story_place(backend); },
    };
}


//
//  Straight on
//

StoryGoOn read_story_go_on(const JsonObject& args){
    Pokemon::reject_unknown_keys(args, {"toward", "until", "places", "limit_s", "or_skip_to"});
    StoryGoOn ret;
    ret.degrees = args.get_double_throw("toward");
    if (!(ret.degrees >= 0 && ret.degrees < 360)){
        throw ParseException("a direction goes from 0 to 359 degrees");
    }
    const std::string& until = args.get_string_throw("until");
    if (until == "battle"){
        ret.until = StoryGoOn::Until::BATTLE;
    }else if (until == "scene"){
        ret.until = StoryGoOn::Until::SCENE;
    }else if (until == "place"){
        ret.until = StoryGoOn::Until::PLACE;
        ret.places = read_places(args);
    }else{
        throw ParseException(std::format("a way goes on until a \"battle\", a \"scene\" or a \"place\", not \"{}\"", until));
    }
    if (ret.places.empty() && args.get_value("places") != nullptr){
        throw ParseException("only a way to a place needs its name");
    }
    if (const JsonValue* limit = args.get_value("limit_s")){
        const int64_t seconds = limit->to_integer_throw();
        if (seconds < 10 || seconds > 3600){
            throw ParseException("limit_s goes from 10 to 3600");
        }
        ret.limit = std::chrono::seconds(seconds);
    }
    if (args.get_value("or_skip_to") != nullptr){
        ret.or_skip_to = args.get_string_throw("or_skip_to");
    }
    return ret;
}

namespace{

class GoOn{
public:
    GoOn(SwShStoryBackend& backend, const StoryGoOn& way, const StoryGuide& guide)
        : m_backend(backend)
        , m_way(way)
        , m_arrival(backend, way.places, guide)
    {}

    StoryResult run(){
        if (m_way.until == StoryGoOn::Until::PLACE && m_arrival.is_there_already()){
            return std::nullopt;
        }
        Milliseconds walked = 0ms;
        while (walked < m_way.limit){
            const WallClock start = m_backend.now();
            const Ahead ahead = walk_ahead();
            walked += std::chrono::duration_cast<Milliseconds>(m_backend.now() - start);
            switch (ahead){
            case Ahead::FREE:
                m_sidesteps = 0;
                m_talks = 0;
                break;
            case Ahead::BLOCKED:
                sidestep();
                break;
            case Ahead::SCENE:
                if (StoryResult failure = play(); failure || m_done){
                    return failure;
                }
                break;
            }
        }
        return StoryFailure{
            .code = "way_not_found",
            .detail = std::format(
                "{} s of walking to {:.0f} degrees did not lead to {}",
                m_way.limit.count() / 1000, m_way.degrees, goal_name()
            )
        };
    }

private:
    enum class Ahead{
        FREE,
        //  Something that says nothing.
        BLOCKED,
        //  A text, a door, a battle.
        SCENE,
    };

    Ahead walk_ahead(){
        const StoryResult stopped = walk_story(m_backend, StoryWalk{.legs = {{m_way.degrees, 4000ms}}, .end = StoryWalkEnd::WALL});
        if (stopped){
            return stopped->code == "walk_no_wall" ? Ahead::FREE : Ahead::SCENE;
        }
        if (m_talks >= 2){
            //  They say it again and do not let the player through.
            return Ahead::BLOCKED;
        }
        m_backend.tap(BUTTON_A, 400ms);
        if (m_backend.wait_for_screen(2500ms, [](const StoryScreen& screen){
            return screen.dialog_or_fade() || screen.battle_slot;
        })){
            m_talks++;
            return Ahead::SCENE;
        }
        return Ahead::BLOCKED;
    }

    //  To the right and to the left by turns, and each time further.
    void sidestep(){
        constexpr size_t FARTHEST = 12;
        const size_t steps = m_sidesteps % FARTHEST + 1;
        const double degrees = std::fmod(m_way.degrees + (m_sidesteps % 2 == 0 ? 90 : 270), 360);
        m_backend.stick(degrees, Milliseconds((int64_t)steps * 450), 200ms, Pokemon::StoryPace::WALK);
        m_sidesteps++;
        m_talks = 0;
    }

    StoryResult play(){
        const bool until_battle = m_way.until == StoryGoOn::Until::BATTLE;
        StoryResult failure = mash_story(m_backend, StoryMash{.until_battle = until_battle, .timeout = SCENES});
        if (until_battle){
            m_done = !failure;
            //  The player can walk again: on to the next scene.
            return failure && failure->code == "battle_not_started" ? std::nullopt : failure;
        }
        if (!failure){
            m_done = m_way.until == StoryGoOn::Until::SCENE || m_arrival.after_scene() == Arrival::There::YES;
        }
        return failure;
    }

    std::string goal_name() const{
        switch (m_way.until){
        case StoryGoOn::Until::BATTLE:  return "a battle";
        case StoryGoOn::Until::SCENE:   return "a scene";
        case StoryGoOn::Until::PLACE:   break;
        }
        return m_way.places.front();
    }

    SwShStoryBackend& m_backend;
    const StoryGoOn& m_way;
    Arrival m_arrival;
    //  Since the way ahead was free.
    size_t m_sidesteps = 0;
    //  With who stands in the way, at this place.
    size_t m_talks = 0;
    bool m_done = false;
};

}   //  namespace

StoryResult go_on_story(SwShStoryBackend& backend, const StoryGoOn& way, const StoryGuide& guide){
    return or_skip_story(GoOn(backend, way, guide).run(), way.or_skip_to);
}


//
//  Searches
//

StoryPlaceSearch read_story_place_search(const JsonObject& args){
    Pokemon::reject_unknown_keys(args, {"explore", "places", "from_wrong_door", "searches", "or_skip_to"});
    StoryPlaceSearch ret{.explore = read_story_explore(args.get_object_throw("explore"))};
    if (args.get_value("places") != nullptr){
        ret.places = read_places(args);
    }
    if (ret.explore.count != 1 || ret.explore.end == StoryExplore::End::HINTS){
        throw ParseException("a search for a place ends at a scene, a battle, a door or an area, and counts nothing");
    }
    if (const JsonValue* hints = args.get_value("from_wrong_door")){
        ret.from_wrong_door = read_story_hints(hints->to_array_throw());
        if (ret.explore.end != StoryExplore::End::FADE_BLACK){
            throw ParseException("only a search for a black fade can find a wrong door");
        }
    }
    if (const JsonValue* searches = args.get_value("searches")){
        const int64_t most = searches->to_integer_throw();
        if (most < 1 || most > 10){
            throw ParseException("searches goes from 1 to 10");
        }
        ret.searches = (size_t)most;
    }
    if (args.get_value("or_skip_to") != nullptr){
        ret.or_skip_to = args.get_string_throw("or_skip_to");
    }
    return ret;
}

namespace{

//  A text that starts by itself behind a door. No house has one, so the story goes
//  on here. The fade can also be the start of a scene, and no door.
bool scene_behind_door(SwShStoryBackend& backend){
    return backend.wait_for_screen(6s, [](const StoryScreen& screen){
        return screen.dialog == StoryDialog::WHITE || screen.battle_slot;
    });
}

StoryResult search_place(SwShStoryBackend& backend, const StoryPlaceSearch& search, const StoryGuide& guide){
    Arrival arrival(backend, search.places, guide);
    if (!search.places.empty() && arrival.is_there_already()){
        return std::nullopt;
    }
    const bool to_door =
        search.explore.end == StoryExplore::End::FADE_BLACK || search.explore.end == StoryExplore::End::FADE_WHITE;
    StoryExplore explore = search.explore;
    if (!search.places.empty()){
        explore.arrived = [&]{ return arrival.surely(); };
    }
    //  A new try goes into the same wrong doors again, each from the one before it, and
    //  only its last search knows that its door was wrong. So the others do not count.
    constexpr int64_t MOST_KNOWN = 6;
    const std::string known_key = "wrong doors on the way of " + search.explore.id;
    const int64_t known = to_door ? std::clamp<int64_t>(backend.learned(known_key).value_or(0), 0, MOST_KNOWN) : 0;
    //  Nor do a few scenes that were no door.
    constexpr size_t MOST_SCENES = 3;
    size_t scenes = 0;
    for (size_t c = 1;; c++){
        if (StoryResult failure = guide.explore(explore)){
            //  A scene can have led there all the same.
            return !is_final(*failure) && arrival.surely() ? std::nullopt : failure;
        }
        const bool scene = to_door && scene_behind_door(backend);
        if (StoryResult failure = mash_story(backend, StoryMash{.timeout = SCENES})){
            return failure;
        }
        if (search.places.empty()){
            return std::nullopt;
        }
        const Arrival::There there = to_door ? arrival.behind_door() : arrival.after_scene();
        if (there == Arrival::There::YES || (to_door && there == Arrival::There::UNCLEAR)){
            return std::nullopt;
        }
        if (scene){
            scenes = std::min(scenes + 1, MOST_SCENES);
            backend.last_door = {};
        }
        if (c >= search.searches + (size_t)known + scenes){
            if (to_door && search.searches > 1){
                backend.learn(known_key, std::min(known + (int64_t)search.searches - 1, MOST_KNOWN));
            }
            return StoryFailure{
                .code = "wrong_place",
                .detail = std::format("{}: {} searches did not lead to {}", search.explore.id, c, search.places.front())
            };
        }

        //  What was learned holds only from the same start.
        explore.id = std::format("{} ({})", search.explore.id, c + 1);
        if (scene || search.from_wrong_door.empty()){
            backend.log(std::format("Search: this is not {} yet. Searching on.", search.places.front()));
            continue;
        }
        backend.log(std::format("Search: this is not {}. Out again, and on to the next door.", search.places.front()));
        if (StoryResult failure = walk_story(backend, StoryWalk{.legs = {{180, 6000ms}}, .end = StoryWalkEnd::FADE_BLACK})){
            //  As a wrong place, so that the next try does not go in there again.
            return StoryFailure{
                .code = "wrong_place",
                .detail = std::format(
                    "{}: search {} did not lead to {}, and there was no way out again ({})",
                    search.explore.id, c, search.places.front(), *failure
                )
            };
        }
        if (StoryResult failure = mash_story(backend, StoryMash{.timeout = 1min})){
            return failure;
        }
        explore.hints = search.from_wrong_door;
    }
}

}   //  namespace

StoryResult search_story_place(SwShStoryBackend& backend, const StoryPlaceSearch& search, const StoryGuide& guide){
    return or_skip_story(search_place(backend, search, guide), search.or_skip_to);
}


//
//  Skips
//

StoryResult or_skip_story(StoryResult failure, const std::string& to){
    if (failure && !to.empty() && !is_final(*failure)){
        return skip_to(to, std::format("{}", *failure));
    }
    return failure;
}

StoryResult skip_by_story_place(const std::string& place, bool there, const std::string& to, const StoryGuide& guide){
    const std::string name = guide.place();
    if ((name == place) != there){
        return std::nullopt;
    }
    return skip_to(to, name.empty()
        ? std::string("the place of the player cannot be read")
        : std::format("the player is in {}", name)
    );
}



}
}
}
