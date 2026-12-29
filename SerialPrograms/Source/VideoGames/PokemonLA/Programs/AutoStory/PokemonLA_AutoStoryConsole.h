/*  Pokemon Legends: Arceus - AutoStory, on a console
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Does the steps of the story in the game: reads the map, walks along a route
 *  over it, looks for the mark of the mission, talks, fights and catches.
 *
 */

#ifndef PokemonAutomation_PokemonLA_AutoStoryConsole_H
#define PokemonAutomation_PokemonLA_AutoStoryConsole_H

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>
#include "CommonFramework/Language.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "VideoGames/PokemonLA/PokemonLA_WeatherAndTime.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_LegendsArceusHands.h"
#include "PokemonLA_AutoStoryAnswers.h"
#include "PokemonLA_AutoStoryRun.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{


enum class StoryCount{ BATTLE, CATCH, LOSS };

struct StoryConsoleOptions{
    Language language = Language::English;
    std::string starter = "Rowlet";
    std::string companion = "Adaman";
    std::function<void(StoryCount)> count;
    //  A line for the log and the stream: "Mission 5: walking to Mai".
    std::function<void(const std::string&)> tell;
};


//  Which rides the story has given by the start of a segment.
struct StoryRides{
    bool wyrdeer = false;
    bool basculegion = false;
    bool sneasler = false;
};
StoryRides rides_of(size_t segment);


class MissionMarkerTracker;

class StoryConsole final : public StoryGame{
public:
    StoryConsole(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        const StoryConsoleOptions& options, const StoryPlace& place
    );
    virtual ~StoryConsole();

    //  The last fail() came after a battle was lost.
    bool was_lost() const{ return m_was_lost; }

    virtual void log(const std::string& text) override;
    virtual StorySight look() override;
    virtual StoryEnd follow(const AutoStoryData::Step& step) override;
    virtual StoryEnd choose_starter(const AutoStoryData::Step& step) override;
    virtual StoryEnd catch_pokemon(const AutoStoryData::Step& step) override;
    virtual StoryEnd noble(const AutoStoryData::Step& step) override;
    virtual StoryEnd special(const AutoStoryData::Step& step) override;
    virtual StoryEnd travel(const AutoStoryData::Step& step) override;
    virtual StoryEnd train(const AutoStoryData::Step& step, int level) override;
    virtual StoryEnd research(const AutoStoryData::Step& step, bool& ready) override;
    virtual StoryEnd balls(const AutoStoryData::Step& step) override;
    virtual StoryEnd rest(const AutoStoryData::Step& step) override;
    virtual void save() override;
    [[noreturn]] virtual void fail(const std::string& why, bool lost) override;

private:
    using Screen = AIPlaysAll::ClaudePlays::LegendsArceus::Screen;
    class Reader;

    struct MapSight{
        bool open = false;
        //  Of the five regions. -1: none of them.
        int region = -1;
        bool village = false;
        std::optional<MapArrow> arrow;
        std::optional<MapPoint> mark;
        std::string title;
        std::string objective;
    };

    //  What went on until the player could walk again.
    struct Talk{
        bool lost = false;
        //  Texts, questions and battles.
        size_t events = 0;
        std::string said;
    };

    enum class Way{
        THERE,
        //  Something else is on the screen: a text, a battle.
        EVENT,
        //  There is no way, or nothing to go by.
        STUCK,
    };

private:
    //  Goes through all that is on the screen. "menu": is asked first, with a
    //  screen that the readers do not know; true: it did something about it.
    Talk talk(const std::function<bool()>& menu = nullptr);
    void answer(Talk& talk);
    void fight(Talk& talk);
    bool choose_region(AutoStoryData::Area area, const char* travel);
    void leave_map();

    //  "words": also the panel of the mission.
    MapSight read_map(bool words);

    //  With the stick, "degrees" to the right.
    void turn(double degrees);
    Way walk_to(const MapPoint& to, double close, std::chrono::seconds limit);
    //  In pixels of the map for each second: what it learned so far.
    double& speed_of(bool riding);
    //  To the mark in the world, and A there.
    Way go_to_mark();
    //  Until the mark is in sight. False: it is not, all the way round.
    bool find_mark(MissionMarkerTracker& tracker, Screen& event);
    void get_on(const RegionGrid& grid, const MapPoint& at, const MapPoint& next);
    void get_off();

    //  Travels by the map. "by_map": there is a fast travel point near by.
    StoryEnd go_to_area(AutoStoryData::Area area, const char* travel);
    StoryEnd go_to_place(const AutoStoryData::Place& place);
    //  To the travel point of this region that is nearest to "to", when that saves
    //  a good part of the way.
    void hop_near(const MapPoint& to);
    bool hop(const char* travel);

    //  Looks around for a wild Pokemon near "middle". "wanted": its name, or
    //  empty. What ZL locks on to, or empty.
    std::string look_for(const std::string& wanted, const std::optional<MapPoint>& middle, size_t looks, bool& event);
    //  A battle with the next wild Pokemon. AGAIN: there was none.
    StoryEnd wild_battle(const AutoStoryData::Place& place);
    StoryEnd rest_at(const AutoStoryData::Place& place, TimeOfDay time);
    StoryEnd to_village(std::string* said = nullptr);
    //  The level of the Pokemon in the hand. 0: not read.
    int own_level();

    StoryEnd do_at_mark(const AutoStoryData::Step& step, const std::function<bool()>& menu);
    bool craft_menu();
    bool mirror_menu();

    void tell(const std::string& text);
    void trouble(const std::string& text);
    void count(StoryCount what);
    std::string read(double x, double y, double width, double height);

private:
    SingleSwitchProgramEnvironment& m_env;
    ProControllerContext& m_context;
    const StoryConsoleOptions m_options;
    const StoryPlace& m_place;
    std::unique_ptr<Reader> m_reader;
    AIPlaysAll::ClaudePlays::RoutineTools m_tools;
    StoryAnswers m_answers;
    bool m_was_lost = false;

    MapSight m_map;
    RegionGrid m_grid;
    //  What did not work on the ground of each region, from an older picture.
    std::map<int, RegionGrid> m_ground;
    //  Travel points that are not in the list of the game yet.
    std::set<std::string> m_no_travel;

    //  Learned on the way.
    double m_turn_rate = 0.10;      //  degrees for each ms
    double m_speed_foot = 3.5;      //  pixels of the map for each second
    double m_speed_ride = 7;
    double m_speed_village = 20;

    std::string m_last_question;
    size_t m_same_question = 0;
    int m_level = 0;
    size_t m_battles_since_rest = 0;
    size_t m_fainted = 0;
    std::map<std::string, size_t> m_caught;
};


}
}
}
#endif
