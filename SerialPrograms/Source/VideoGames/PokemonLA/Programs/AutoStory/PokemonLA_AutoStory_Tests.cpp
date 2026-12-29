/*  Pokemon LA AutoStory Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "Tests/ImageUnitTest.h"
#include "VideoGames/PokemonLA/PokemonLA_TravelLocations.h"
#include "VideoGames/PokemonLA/Inference/Map/PokemonLA_MissionReader.h"
#include "VideoGames/PokemonLA/Inference/Map/PokemonLA_RegionMapReader.h"
#include "VideoGames/PokemonLA/Inference/Objects/PokemonLA_MissionMarkerDetector.h"
#include "PokemonLA_AutoStoryAnswers.h"
#include "PokemonLA_AutoStoryBattle.h"
#include "PokemonLA_AutoStoryConsole.h"
#include "PokemonLA_AutoStoryData.h"
#include "PokemonLA_AutoStoryRun.h"
#include "PokemonLA_AutoStory_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{


namespace{

using namespace AutoStoryData;


//
//  The script.
//

class Test_AutoStoryData : public UnitTest{
public:
    Test_AutoStoryData() : UnitTest("PokemonLA::AutoStory - the script") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const std::vector<Segment>& segments = all_segments();
        std::set<std::string> ids;
        int mission = 1;
        int level = 0;
        int stars = 0;
        for (const Segment& segment : segments){
            const std::string id = segment.id;
            if (!ids.insert(id).second){
                return id + " is there twice.";
            }
            if (segment.mission != mission && segment.mission != mission + 1){
                return id + ": a mission is left out before it.";
            }
            mission = segment.mission;
            const std::string start = (mission < 10 ? "M0" : "M") + std::to_string(mission) + "_";
            if (id.compare(0, start.size(), start) != 0){
                return id + " is not named after its mission.";
            }
            if (segment.steps.empty()){
                return id + " has no steps.";
            }
            for (const Step& step : segment.steps){
                const std::string where = id + ", " + step.label;
                if (*step.place != '\0'){
                    place_of(step.place);
                }
                switch (step.type){
                case StepType::FOLLOW:
                    if (step.number < 1){
                        return where + ": how often?";
                    }
                    break;
                case StepType::TRAIN:
                    if (step.number <= level){
                        return where + ": below an earlier training.";
                    }
                    level = step.number;
                    break;
                case StepType::RANK:
                    if (step.number != stars + 1){
                        return where + ": a star is left out.";
                    }
                    stars = step.number;
                    break;
                case StepType::TRAVEL:
                    if (place_of(step.place).travel == nullptr){
                        return where + ": there is no travelling there.";
                    }
                    break;
                default:
                    break;
                }
            }
        }
        if (mission != (int)all_missions().size() || stars != 5){
            return "The story ends too early.";
        }
        for (const Place& place : all_places()){
            const bool on_a_map = place.area != Area::VILLAGE && place.area != Area::ELSEWHERE;
            size_t column = 0;
            size_t row = 0;
            if (on_a_map && !RegionGrid::square_of(place.at, column, row)){
                return std::string(place.name) + " is not on the map.";
            }
            if (place.travel != nullptr &&
                TravelLocations::instance().database_including_village().find_slug(place.travel) == nullptr
            ){
                return std::string("No such travel point: ") + place.travel;
            }
        }
        return true;
    }
};


class Test_AutoStoryWords : public UnitTest{
public:
    Test_AutoStoryWords() : UnitTest("PokemonLA::AutoStory - the words of the game") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        if (!says_words("Speak with Captain Cyliene", "kamado|captain+cyllene") ||
            says_words("Speak with the captain", "kamado|captain+cyllene") ||
            says_words("Points, and then Cyllene", "points+!cyllene") ||
            !says_words("Enough points", "points+!cyllene") ||
            says_words("Anything", "")
        ){
            return "Wrong words.";
        }
        if (mission_of("The Galaxy Team's Entry Trlal") != 2 || mission_of("A Request from Mai") != 5 ||
            mission_of("The Trial of Lake Valor") != 15 || mission_of("The Trial of Lake Verity") != 14 ||
            mission_of("Berry Helpful") != 0 || mission_of("") != 0
        ){
            return "Wrong mission.";
        }

        struct Case{
            const char* from;
            const char* title;
            const char* objective;
            const char* segment;
            size_t step;
            bool sure;
        };
        const Case CASES[] = {
            //  In the order of the game.
            {"M01_01_BEACH",        "In an Unfamiliar Land",        "Go to the Wallflower",                     "M01_02_VILLAGE", 1, true},
            {"M01_02_VILLAGE",      "In an Unfamiliar Land",        "Lie down on the futon",                    "M01_02_VILLAGE", 2, true},
            {"M01_02_VILLAGE",      "In an Unfamiliar Land",        "Captain Cyllene knows of a trial",         "M01_02_VILLAGE", 3, true},
            {"M02_01_STARTER",      "The Galaxy Team's Entry Trial", "Choose your first partner",               "M02_01_STARTER", 2, true},
            {"M02_01_STARTER",      "The Galaxy Team's Entry Trial", "Use the mirror",                          "M02_03_SURVEY_CORPS", 2, true},
            {"M03_01_CRAFTING",     "The Basics of Crafting",       "At the workbench, make balls",             "M03_01_CRAFTING", 2, true},
            {"M04_01_TASKS",        "Getting to Work on Research Tasks", "Report to Laventon for points",       "M04_02_FIRST_STAR", 1, true},
            {"M04_02_FIRST_STAR",   "Getting to Work on Research Tasks", "Cyllene: enough points for the rank", "M04_02_FIRST_STAR", 2, true},
            {"M05_01_MAI",          "A Request from Mai",           "An alpha is on Deertrack Heights",         "M05_02_WYRDEER", 1, true},
            {"M05_02_WYRDEER",      "Summoned by Commander Kamado", "The commander waits in his office",        "M06_01_SUMMONED", 1, true},
            {"M06_01_SUMMONED",     "The Frenzy of the Lord of the Woods", "Your captain has a mission",        "M07_01_HEARTWOOD", 1, true},
            {"M07_01_HEARTWOOD",    "The Frenzy of the Lord of the Woods", "Lian at Grandtree Arena on Kleavor", "M07_01_HEARTWOOD", 4, true},
            {"M07_01_HEARTWOOD",    "The Frenzy of the Lord of the Woods", "Teatime Balls, with Lian and Irida", "M07_02_FLUTE", 1, true},
            //  Back, and what is not known.
            {"M07_03_KLEAVOR",      "The Frenzy of the Lord of the Woods", "Lian in the Heartwood",             "M07_01_HEARTWOOD", 4, true},
            {"M07_03_KLEAVOR",      "The Frenzy of the Lord of the Woods", "Something new",                     "M07_03_KLEAVOR", 1, false},
            {"M07_03_KLEAVOR",      "Berry Helpful",                "Kamado wants berries",                     "M07_03_KLEAVOR", 1, false},
            {"M01_01_BEACH",        "The Counterpart",              "Something new",                            "M18_01_ORIGIN_BALL", 1, true},
        };
        for (const Case& test : CASES){
            Position from;
            while (std::string(all_segments()[from.segment].id) != test.from){
                from.segment++;
            }
            const Position found = find_position(from, test.title, test.objective);
            if (all_segments()[found.segment].id != std::string(test.segment) || found.step + 1 != test.step || found.sure != test.sure){
                return std::string(test.objective) + ": " + all_segments()[found.segment].id + ", step " +
                    std::to_string(found.step + 1) + (found.sure ? "" : ", not sure");
            }
        }

        const MissionText text = mission_text_of("4\nA Request from Mai\nBattle the alpha\nupon the heights.\n");
        if (text.title != "A Request from Mai" || text.objective.find("alpha") == std::string::npos){
            return "The panel: [" + text.title + "] [" + text.objective + "]";
        }
        return true;
    }
};


class Test_AutoStoryAnswers : public UnitTest{
public:
    Test_AutoStoryAnswers() : UnitTest("PokemonLA::AutoStory - what to answer") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        struct Case{
            const char* question;
            std::vector<std::string> answers;
            size_t wanted;
        };
        const Case CASES[] = {
            {"Would you like to choose Cyndaquil?", {"Yes", "No"}, 0},
            {"Are you ready?", {"Not yet", "I'm ready!"}, 1},
            {"Where to?", {"Return to Jubilife Village", "Stay here"}, 1},
            {"Whom will you go with?", {"Irida", "Adaman"}, 1},
            {"How many eyes?", {"13131", "60131", "11111"}, 1},
            {"The lord is still in a frenzy.", {"Admit defeat", "Continue battle from here"}, 1},
            {"Do you want to give up?", {"Yes", "No"}, 1},
        };
        StoryAnswers how;
        for (const Case& test : CASES){
            const size_t answer = answer_for(test.question, test.answers, how);
            if (answer != test.wanted){
                return std::string(test.question) + " " + std::to_string(answer);
            }
        }
        how.companion = "Irida";
        how.to_village = true;
        if (answer_for("With whom?", {"Irida", "Adaman"}, how) != 0 || answer_for("Where to?", {"Stay here", "To the village"}, how) != 1){
            return "Not as it was asked for.";
        }
        //  The same question again: another answer.
        if (answer_for("Hm?", {"Yes", "No"}, how, 1) != 1 || answer_for("Hm?", {"Yes", "No"}, how, 2) != 0){
            return "The same answer again.";
        }
        if (points_to_next_star("Research points\nTo next rank\n1,250 pts\n500 pts") != 500 ||
            points_to_next_star("To next rank 0 pts") != 0 || points_to_next_star("Research points 20 pts") != -1
        ){
            return "Wrong points: " + std::to_string(points_to_next_star("Research points\nTo next rank\n1,250 pts\n500 pts"));
        }
        return true;
    }
};


class Test_AutoStoryMoves : public UnitTest{
public:
    Test_AutoStoryMoves() : UnitTest("PokemonLA::AutoStory - which move") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const std::pair<const char*, const char*> NAMES[] = {
            {"Lv. 5\nTogepi 9", "Togepi"}, {"Growlithe", "Growlithe-Hisui"}, {"Mime Jr. Lv. 12", "Mime Jr."},
            {"nothing here", ""},
        };
        for (const auto& [text, wanted] : NAMES){
            if (pokemon_in_text(text) != wanted){
                return std::string(text) + ": " + pokemon_in_text(text);
            }
        }
        const auto best = [](const char* own, const char* foe, const std::vector<std::pair<const char*, int>>& moves){
            BattleSight sight;
            sight.own = own;
            sight.foe = foe;
            for (const auto& [name, pp] : moves){
                BattleMoveRow row;
                row.name = name;
                row.pp = pp;
                sight.moves.push_back(std::move(row));
            }
            return best_move(sight);
        };
        if (best("Oshawott", "Geodude", {{"Tackle", 30}, {"Water Pulse", 20}}) != 1){
            return "Not Water Pulse against Geodude.";
        }
        if (best("Gastly", "Bidoof", {{"Shadow Ball", 10}, {"Tackle", 30}}) != 1){
            return "Shadow Ball does nothing to Bidoof.";
        }
        if (best("Oshawott", "Geodude", {{"Tackle", 30}, {"Water Pulse", 0}}) != 0){
            return "There is no Water Pulse left.";
        }
        if (best("Cyndaquil", "Bidoof", {{"Leer", 30}, {"Smokescreen", 20}, {"Quick Attack", 20}}) != 2){
            return "A move that does no damage.";
        }
        //  Nothing is known: the first that is there.
        if (best("", "", {{"", -1}, {"Ember", 25}}) != 1){
            return "Not the move that is there.";
        }
        return true;
    }
};



//
//  The map: where the player is, and the way to every place of the story.
//

const char* const MAPS = "PokemonLA/MMOSpriteMatcher/macOS_bright/";

class Test_AutoStoryArrow : public ImageUnitTest{
public:
    Test_AutoStoryArrow(const std::string& file, bool there, MapPoint at = {}, double direction = 0)
        : ImageUnitTest("PokemonLA::AutoStoryArrow - " + file, {file})
        , m_there(there)
        , m_at(at)
        , m_direction(direction)
    {}

    virtual UnitTestResult run_on_images(Logger& logger, CancellableScope& scope, const std::vector<ImageRGB32>& images) const override{
        const std::optional<MapArrow> arrow = read_map_arrow(images[0]);
        if (arrow.has_value() != m_there){
            return arrow ? "An arrow at " + point(arrow->at) + "." : std::string("No arrow.");
        }
        if (arrow && (map_distance(arrow->at, m_at) > 6 || std::abs(map_turn(arrow->direction, m_direction)) > 12)){
            return "The arrow at " + point(arrow->at) + ", to " + std::to_string((int)arrow->direction) + " degrees.";
        }
        return true;
    }

private:
    static std::string point(const MapPoint& at){
        return std::to_string((int)at.x) + ", " + std::to_string((int)at.y);
    }
    const bool m_there;
    const MapPoint m_at;
    const double m_direction;
};

class Test_AutoStoryRoutes : public ImageUnitTest{
public:
    //  "islands": the places that nobody gets to without Basculegion.
    Test_AutoStoryRoutes(const std::string& file, Area area, const char* camp, std::set<std::string> islands)
        : ImageUnitTest("PokemonLA::AutoStoryRoutes - " + file, {file})
        , m_area(area)
        , m_camp(camp)
        , m_islands(std::move(islands))
    {}

    virtual UnitTestResult run_on_images(Logger& logger, CancellableScope& scope, const std::vector<ImageRGB32>& images) const override{
        const RegionGrid grid = read_region_grid(images[0]);
        const MapPoint from = place_of(m_camp).at;
        RouteRules swimming;
        swimming.swim = true;
        for (const Place& place : all_places()){
            if (place.area != m_area || place.id == m_camp){
                continue;
            }
            const std::string where = std::string("To ") + place.name + ": ";
            const double straight = map_distance(from, place.at);
            const std::vector<MapPoint> route = plan_route(grid, from, place.at, RouteRules{});
            //  The name of Lake Acuity lies over its shore: on foot is not known there.
            if (std::string(place.id) != "LAKE_ACUITY" && route.empty() != (m_islands.count(place.id) != 0)){
                return where + (route.empty() ? "no way." : "a way without swimming.");
            }
            if (!route.empty() && route_length(from, route) > straight * 1.6 + 20){
                return where + "a way of " + std::to_string((int)route_length(from, route)) + ", not " + std::to_string((int)straight) + ".";
            }
            if (route_water(grid, from, route) > 40){
                return where + "too much water.";
            }
            const std::vector<MapPoint> over_water = plan_route(grid, from, place.at, swimming);
            if (over_water.empty() || map_distance(over_water.back(), place.at) > 1){
                return where + "no way on Basculegion.";
            }
        }
        //  What did not work is not tried again.
        if (m_area == Area::FIELDLANDS){
            const MapPoint to = place_of("HORSESHOE").at;
            const MapPoint middle{(from.x + to.x) / 2, (from.y + to.y) / 2};
            RegionGrid blocked = grid;
            blocked.block(middle, 24);
            for (const MapPoint& corner : plan_route(blocked, from, to, RouteRules{})){
                if (map_distance(corner, middle) < 12){
                    return "Again through what is blocked.";
                }
            }
        }
        return true;
    }

private:
    const Area m_area;
    const std::string m_camp;
    const std::set<std::string> m_islands;
};

//  The mark of the mission, drawn on a picture of the map and of the village.
class Test_AutoStoryMark : public ImageUnitTest{
public:
    Test_AutoStoryMark(const std::string& file)
        : ImageUnitTest("PokemonLA::AutoStoryMark - " + file, {file})
    {}

    virtual UnitTestResult run_on_images(Logger& logger, CancellableScope& scope, const std::vector<ImageRGB32>& images) const override{
        if (const std::optional<MapPoint> none = read_map_mission(images[0])){
            return "A mark at " + std::to_string((int)none->x) + ", " + std::to_string((int)none->y) + " where there is none.";
        }
        for (const MapPoint& at : {MapPoint{700, 300}, MapPoint{1003, 640}, MapPoint{1290, 455}}){
            ImageRGB32 screen = images[0].copy();
            draw_mission_marker(screen, at.x / 1920, at.y / 1080, MAP_MARK_SIZE);
            const std::optional<MapPoint> mark = read_map_mission(screen);
            if (!mark || map_distance(*mark, at) > 5){
                return "Not found at " + std::to_string((int)at.x) + ", " + std::to_string((int)at.y) + ".";
            }
            screen = images[0].copy();
            draw_mission_marker(screen, at.x / 1920, at.y / 1080);
            const std::vector<MissionMarker> markers = find_mission_markers(screen);
            if (markers.empty() || map_distance(MapPoint{markers[0].x * 1920, markers[0].y * 1080}, at) > 8){
                return "Not seen in the world at " + std::to_string((int)at.x) + ", " + std::to_string((int)at.y) + ".";
            }
        }
        return true;
    }
};



//
//  From step to step, in a pretend game.
//

class Stopped : public std::runtime_error{
public:
    Stopped(const std::string& why, bool was_lost)
        : std::runtime_error(why)
        , lost(was_lost)
    {}
    bool lost;
};

//  Its story is the script itself: each step takes as many turns as it says, and
//  the map says what the next one is.
class PretendGame : public StoryGame{
public:
    StoryPlace truth;
    int turns = 0;
    int level = 5;
    int researched = 0;
    //  The next so many tries at this step are lost.
    std::string hard;
    int hard_times = 0;
    //  Nothing happens at this step.
    std::string stuck;
    bool request_followed = false;

    std::vector<std::string> done;
    size_t trainings = 0;
    size_t saves = 0;

    PretendGame(){ skip(); }

    bool over() const{ return truth.segment >= all_segments().size(); }

    virtual void log(const std::string& text) override{ lines.push_back(text); }
    std::vector<std::string> lines;

    virtual StorySight look() override{
        if (request_followed){
            return StorySight{"Berry Helpful", "Gather berries"};
        }
        if (over()){
            return StorySight{};
        }
        const Segment& segment = all_segments()[truth.segment];
        const std::string when = now().when;
        std::string words;
        if (when.empty()){
            words = std::string("Something the script does not know (") + std::to_string(truth.step) + ")";
        }else{
            words = when.substr(0, when.find('|'));
            for (size_t at; (at = words.find("+!")) != std::string::npos;){
                const size_t end = words.find('+', at + 1);
                words.erase(at, end == std::string::npos ? std::string::npos : end - at);
            }
            std::replace(words.begin(), words.end(), '+', ' ');
        }
        words += std::string(" ") + std::string((size_t)turns, 'x');
        return StorySight{all_missions()[(size_t)segment.mission - 1].title, words};
    }

    virtual StoryEnd follow(const Step& step) override{
        //  The mark leads to where the story is, whatever the script thinks.
        const StepType type = now().type;
        if (type == StepType::RANK && researched >= 3){
            researched = 0;
            next();
            return StoryEnd::DONE;
        }
        if (type != StepType::FOLLOW){
            return StoryEnd::DONE;
        }
        return act(step);
    }
    virtual StoryEnd choose_starter(const Step& step) override{ return act(step, StepType::STARTER); }
    virtual StoryEnd catch_pokemon(const Step& step) override{ return act(step, StepType::CATCH); }
    virtual StoryEnd noble(const Step& step) override{ return act(step, StepType::NOBLE); }
    virtual StoryEnd special(const Step& step) override{ return act(step, StepType::SPECIAL); }
    virtual StoryEnd travel(const Step& step) override{ return act(step, StepType::TRAVEL); }

    virtual StoryEnd train(const Step& step, int wanted) override{
        trainings++;
        level = std::max(level, wanted);
        return StoryEnd::DONE;
    }
    virtual StoryEnd research(const Step& step, bool& ready) override{
        researched += now().type == StepType::RANK ? 1 : 0;
        ready = researched >= 3;
        return StoryEnd::DONE;
    }
    virtual StoryEnd balls(const Step&) override{ return StoryEnd::DONE; }
    virtual StoryEnd rest(const Step&) override{ return StoryEnd::DONE; }
    virtual void save() override{ saves++; }
    [[noreturn]] virtual void fail(const std::string& why, bool lost) override{ throw Stopped(why, lost); }

private:
    const Step& now() const{
        static const Step END{StepType::SAVE, "the end", "", "", 0, ""};
        return over() ? END : all_segments()[truth.segment].steps[truth.step];
    }
    StoryEnd act(const Step& step, StepType type = StepType::FOLLOW){
        const Step& real = now();
        if (real.type != type || real.label == stuck){
            return StoryEnd::DONE;
        }
        if (real.label == hard && hard_times > 0){
            hard_times--;
            return StoryEnd::LOST;
        }
        turns++;
        if (type != StepType::FOLLOW || turns >= real.number){
            next();
        }
        return StoryEnd::DONE;
    }
    void next(){
        done.push_back(now().label);
        turns = 0;
        truth.step++;
        skip();
    }
    //  What only gets the player ready is no part of the story.
    void skip(){
        while (!over()){
            const std::vector<Step>& steps = all_segments()[truth.segment].steps;
            if (truth.step >= steps.size()){
                truth = StoryPlace{truth.segment + 1, 0};
            }else if (is_preparation(steps[truth.step].type)){
                truth.step++;
            }else{
                return;
            }
        }
    }
};

StoryRules whole_story(){
    StoryRules rules;
    rules.last_segment = all_segments().size() - 1;
    return rules;
}

class Test_AutoStoryRun : public UnitTest{
public:
    Test_AutoStoryRun() : UnitTest("PokemonLA::AutoStory - the whole story in a pretend game") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        try{
            return play(logger);
        }catch (Stopped& e){
            return std::string("Stopped: ") + e.what();
        }
    }

private:
    static size_t segment_named(const std::string& id){
        size_t c = 0;
        while (all_segments()[c].id != id){
            c++;
        }
        return c;
    }

    UnitTestResult play(Logger& logger) const{
        {
            PretendGame game;
            StoryPlace place;
            StoryPlace saved;
            size_t segments = 0;
            StoryEvents events;
            std::string wrong;
            events.saved = [&](const StoryPlace& next){
                if (next < saved){
                    wrong = "A save before the last one.";
                }
                saved = next;
            };
            events.segment_done = [&](size_t){ segments++; };
            play_story(game, place, whole_story(), events);
            for (const std::string& line : game.lines){
                logger.log(line);
            }
            if (!game.over()){
                return "The game is not at its end: " + std::string(all_segments()[game.truth.segment].id) +
                    ", step " + std::to_string(game.truth.step + 1);
            }
            if (!wrong.empty()){
                return wrong;
            }
            if (segments < all_segments().size() / 2 || game.saves < all_segments().size()){
                return "Segments: " + std::to_string(segments) + ", saves: " + std::to_string(game.saves);
            }
            size_t trainings = 0;
            int level = 0;
            for (const Segment& segment : all_segments()){
                for (const Step& step : segment.steps){
                    trainings += step.type == StepType::TRAIN ? 1 : 0;
                    level = step.type == StepType::TRAIN ? step.number : level;
                }
            }
            if (game.trainings != trainings || game.level != level){
                return "Trained " + std::to_string(game.trainings) + " times, to level " + std::to_string(game.level) + ".";
            }
        }
        {
            //  Two lost battles: four levels more, and on.
            PretendGame game;
            game.truth = StoryPlace{segment_named("M07_03_KLEAVOR"), 3};
            game.hard = "Kleavor";
            game.hard_times = 2;
            StoryPlace place{segment_named("M07_03_KLEAVOR"), 0};
            StoryRules rules = whole_story();
            rules.last_segment = place.segment;
            rules.extra_levels = 1;
            play_story(game, place, rules, StoryEvents{});
            if (game.level != 19 + 1 + 4 || game.done.front() != "Kleavor"){
                return "After two losses: level " + std::to_string(game.level) + ".";
            }
            game = PretendGame();
            game.truth = StoryPlace{place.segment - 1, 3};
            game.hard = "Kleavor";
            game.hard_times = 100;
            place = StoryPlace{segment_named("M07_03_KLEAVOR"), 0};
            try{
                play_story(game, place, rules, StoryEvents{});
                return "Lost for ever, and it goes on.";
            }catch (Stopped& e){
                if (!e.lost){
                    return std::string("Not told as a loss: ") + e.what();
                }
            }
        }
        {
            //  Started at the wrong place: the game is further, or not that far.
            for (const auto& [set, real] : {
                std::pair<const char*, const char*>{"M01_01_BEACH", "M10_02_PALINA"},
                std::pair<const char*, const char*>{"M08_04_AREZU", "M08_02_CALABA"},
                std::pair<const char*, const char*>{"M12_01_FIFTH_STAR", "M05_01_MAI"},
            }){
                PretendGame game;
                game.truth = StoryPlace{segment_named(real), 0};
                StoryPlace place{segment_named(set), 0};
                play_story(game, place, whole_story(), StoryEvents{});
                if (!game.over()){
                    return std::string("Set to ") + set + ", and the game was at " + real + ".";
                }
            }
        }
        {
            //  Nothing happens any more, and a request in the place of the mission.
            PretendGame game;
            game.stuck = "Palina on the Veilstone Cape";
            StoryPlace place;
            try{
                play_story(game, place, whole_story(), StoryEvents{});
                return "Stuck, and it goes on.";
            }catch (Stopped& e){
                if (std::string(e.what()).find(game.stuck) == std::string::npos || all_segments()[place.segment].id != std::string("M10_02_PALINA")){
                    return std::string("Stuck: ") + e.what();
                }
            }
            game = PretendGame();
            game.request_followed = true;
            place = StoryPlace{};
            try{
                play_story(game, place, whole_story(), StoryEvents{});
                return "A request, and it goes on.";
            }catch (Stopped& e){
                if (std::string(e.what()).find("press Y") == std::string::npos){
                    return std::string("A request: ") + e.what();
                }
            }
        }
        const StoryRides rides = rides_of(segment_named("M11_01_FOURTH_STAR"));
        if (!rides.wyrdeer || !rides.basculegion || rides.sneasler){
            return "Wrong rides in mission 11.";
        }
        return true;
    }
};


}



void add_tests_AutoStory(UnitTestDatabase& database){
    database.add<Test_AutoStoryData>();
    database.add<Test_AutoStoryWords>();
    database.add<Test_AutoStoryAnswers>();
    database.add<Test_AutoStoryMoves>();
    database.add<Test_AutoStoryRun>();

    const std::string maps = MAPS;
    const std::string fieldlands = maps + "Fieldlands/MMO_Region_Fieldlands_04.png";
    const std::string mirelands = maps + "Mirelands/MMO_Region_Mirelands_03.png";
    const std::string coastlands = maps + "Coastlands/MMO_Region_Coastlands_01.png";
    const std::string highlands = maps + "Highlands/MMO_Region_Highlands_02.png";
    const std::string icelands = maps + "Icelands/MMO_Region_Icelands_01.png";
    database.add<Test_AutoStoryArrow>(fieldlands, true, MapPoint{1033, 519}, 210);
    database.add<Test_AutoStoryArrow>(mirelands, true, MapPoint{711, 453}, 288);
    database.add<Test_AutoStoryArrow>(coastlands, true, MapPoint{1251, 770}, 255);
    database.add<Test_AutoStoryArrow>(maps + "Coastlands/MMO_Region_Coastlands_02.png", true, MapPoint{571, 625}, 15);
    database.add<Test_AutoStoryArrow>(highlands, true, MapPoint{1314, 881}, 144);
    database.add<Test_AutoStoryArrow>(maps + "Highlands/MMO_Region_Highlands_03.png", false);
    database.add<Test_AutoStoryArrow>(icelands, true, MapPoint{986, 870}, 141);
    database.add<Test_AutoStoryArrow>("PokemonLA/MapZoomLevelReader/macOS_bright/IcelandsBerryIconLeft_2.png", true, MapPoint{956, 509}, 42);
    database.add<Test_AutoStoryRoutes>(fieldlands, Area::FIELDLANDS, "FIELDLANDS_CAMP", std::set<std::string>{});
    database.add<Test_AutoStoryRoutes>(mirelands, Area::MIRELANDS, "MIRELANDS_CAMP", std::set<std::string>{"LAKE_VALOR"});
    database.add<Test_AutoStoryRoutes>(coastlands, Area::COASTLANDS, "BEACHSIDE_CAMP", std::set<std::string>{"FIRESPIT", "MOLTEN"});
    database.add<Test_AutoStoryRoutes>(highlands, Area::HIGHLANDS, "HIGHLANDS_CAMP", std::set<std::string>{});
    database.add<Test_AutoStoryRoutes>(icelands, Area::ICELANDS, "SNOWFIELDS_CAMP", std::set<std::string>{});
    for (const std::string& file : {fieldlands, mirelands, coastlands, highlands, icelands}){
        database.add<Test_AutoStoryMark>(file);
    }
}


}
}
}
