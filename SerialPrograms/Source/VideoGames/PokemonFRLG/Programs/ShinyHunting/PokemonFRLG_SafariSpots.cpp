/*  Safari Spots
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <random>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStory.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryPlace.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryRescue.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryScript.h"
#include "PokemonFRLG_RepelSpots.h"
#include "PokemonFRLG_SafariSpots.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


const char* const SAFARI_START_MAP = "Safari Zone Center";
const HuntTile SAFARI_START{26, 30};
const char* const SAFARI_GATE_MAP = "Fuchsia City Safari Zone Entrance";
const HuntTile SAFARI_GATE_OUT{4, 4};

namespace{

//  Turns (or casts) in a row without a battle. The mean wait in the grass is a
//  few seconds, and one try lasts a minute.
constexpr int MAX_MISSES = 4;
//  Looks at the way back to the tile.
constexpr int MAX_STEPS_BACK = 20;
constexpr int MAX_UNCLEAR = 4;

}


const std::vector<SafariSpot>& safari_spots(){
    //  Two tiles into the grass from where the AutoStory's way ends: all around
    //  is grass (or a wall) there, so a step too many does not leave it, and no
    //  sign is next to the player. (Tiles: pokefirered, data/layouts.)
    static const std::vector<SafariSpot> SPOTS{
        {
            "center", "Center", "safari_zone_entrance", false, false,
            "CollectSafariCenter", "Safari Zone Center", {24, 27}, {22, 27},
        },
        {
            "east", "East", "safari_zone_area_1_east", false, false,
            "CollectSafariEast", "Safari Zone East", {29, 28}, {31, 28},
        },
        {
            "north", "North", "safari_zone_area_2_north", false, true,
            "CollectSafariNorth", "Safari Zone North", {30, 32}, {32, 32},
        },
        {
            "west", "West", "safari_zone_area_3_west", false, true,
            "CollectSafariWest", "Safari Zone West", {15, 27}, {13, 27},
        },
        {
            "center-fishing", "Center, fishing", "safari_zone_entrance", true, false,
            "FishSafariCenter", "Safari Zone Center", {32, 19}, {32, 19},
        },
    };
    return SPOTS;
}
const SafariSpot& safari_spot(const std::string& slug){
    for (const SafariSpot& spot : safari_spots()){
        if (spot.slug == slug){
            return spot;
        }
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "Unknown place: " + slug);
}

std::vector<HuntSpecies> safari_species(const SafariSpot& spot, bool leafgreen){
    return hunt_species(leafgreen, spot.fishing ? "superrod" : "grass", spot.encounters);
}

double safari_per_hour(const SafariSpot& spot, bool leafgreen){
    if (spot.fishing){
        return 0;
    }
    double ret = 0;
    for (const RepelPlace& place : load_repel_places(leafgreen)){
        if (place.ground != RepelGround::GRASS || place.location != spot.encounters){
            continue;
        }
        for (const HuntSpecies& entry : safari_species(spot, leafgreen)){
            ret += repel_species_per_hour(place, entry.species, 0, false);
        }
    }
    return ret;
}

std::vector<const StoryStep*> safari_route(const StoryScript& script, const SafariSpot& spot){
    std::vector<const StoryStep*> ret;
    for (size_t s = 0; s < script.segment_count; s++){
        const StorySegment& segment = script.segments[s];
        size_t joined = segment.step_count;
        for (size_t k = 0; k < segment.step_count; k++){
            const StoryStep& step = script.step(segment, k);
            if (step.type == StepType::CUTSCENE && std::string(step.label) == "Join the Safari Game"){
                joined = k;
            }
            if (step.type != StepType::DEX || spot.visit != step.label || joined >= k){
                continue;
            }
            for (size_t c = joined + 1; c < k; c++){
                ret.push_back(&script.step(segment, c));
            }
            return ret;
        }
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "The Auto Story has no way to " + spot.visit);
}



SafariHunt::SafariHunt(SafariGame& game, const SafariSpot& spot, int max_games)
    : m_game(game)
    , m_spot(spot)
    , m_max_games(max_games)
{}

SafariEvent SafariHunt::go_to_tile(){
    int unclear = 0;
    bool sideways = false;      //  The step before did nothing: the other axis.
    for (int looks = 0;; looks++){
        if (looks >= MAX_STEPS_BACK){
            m_game.fail(
                "The player does not get to " + m_spot.tile.words() + " of " + m_spot.map + ", from " + m_at.words() + "."
            );
        }
        const std::optional<HuntTile> at = m_game.look(m_spot.map, m_at);
        if (!at){
            const SafariEvent event = m_game.unclear();
            if (event == SafariEvent::SHINY || event == SafariEvent::OVER){
                return event;
            }
            unclear = event == SafariEvent::BATTLE ? 0 : unclear + 1;
            if (unclear >= MAX_UNCLEAR){
                m_game.fail("The picture does not tell where the player is on " + m_spot.map + ".");
            }
            continue;
        }
        unclear = 0;
        if (looks > 0){
            sideways = *at == m_at && !sideways;
        }
        m_at = *at;
        const int dx = m_spot.tile.x - m_at.x;
        const int dy = m_spot.tile.y - m_at.y;
        if (dx == 0 && dy == 0){
            return SafariEvent::DONE;
        }
        const bool along_x = dy == 0 || (dx != 0 && !sideways);
        const DpadPosition direction = along_x
            ? (dx > 0 ? DPAD_RIGHT : DPAD_LEFT)
            : (dy > 0 ? DPAD_DOWN : DPAD_UP);
        const SafariEvent event = m_game.step(direction);
        if (event == SafariEvent::SHINY || event == SafariEvent::OVER){
            return event;
        }
    }
}

SafariEvent SafariHunt::play(bool walk){
    if (walk){
        const SafariEvent event = m_game.walk_in();
        if (event == SafariEvent::SHINY || event == SafariEvent::OVER){
            return event;
        }
        m_at = m_spot.arrive;
    }
    //  The first turn must not go where the player faces after the last step.
    //  Left and right first: unless that is right.
    bool leftright = m_spot.tile.x <= m_spot.arrive.x;
    int misses = 0;
    while (true){
        SafariEvent event = go_to_tile();
        if (event != SafariEvent::DONE){
            return event;
        }
        event = m_game.hunt(leftright);
        leftright = !leftright;
        switch (event){
        case SafariEvent::SHINY:
        case SafariEvent::OVER:
            return event;
        case SafariEvent::BATTLE:
            misses = 0;
            break;
        case SafariEvent::DONE:
            if (++misses >= MAX_MISSES){
                m_game.fail(m_spot.fishing
                    ? "Nothing bit " + std::to_string(misses) + " times in a row. Is the Super Rod registered to SELECT?"
                    : "No battle started " + std::to_string(misses) + " times in a row, in the grass of " + m_spot.map + "."
                );
            }
        }
    }
}

SafariEnd SafariHunt::run(){
    //  A game that is on already: at its start, or at the place itself.
    bool inside = false;
    bool walk = true;
    if (m_game.look(SAFARI_START_MAP, SAFARI_START) == SAFARI_START){
        inside = true;
    }else if (const std::optional<HuntTile> at = m_game.look(m_spot.map, m_spot.tile)){
        inside = true;
        walk = false;
        m_at = *at;
    }else if (!m_game.look(SAFARI_GATE_MAP, {4, 6})){
        m_game.fail_setup(
            "The player does not stand in the gate house of the Safari Zone. Go in from Fuchsia City, stand still "
            "right behind the door, and start again. "
            "(If you are there: is the game box in the settings of FireRed and LeafGreen right?)"
        );
    }
    if (inside){
        m_game.log("A Safari Game is on already: going on with it.");
    }
    while (true){
        if (!inside){
            if (m_games >= m_max_games){
                return SafariEnd::ALL_GAMES;
            }
            if (!m_game.join()){
                return SafariEnd::NOT_JOINED;
            }
            m_games++;
            m_game.log("Safari Game " + std::to_string(m_games) + " of at most " + std::to_string(m_max_games) + ".");
        }
        const SafariEvent event = play(walk);
        if (event == SafariEvent::SHINY){
            return SafariEnd::SHINY;
        }
        m_game.log("The Safari Game is over.");
        inside = false;
        walk = true;
    }
}



namespace{

//  A pretend Safari Zone. Turning drifts now and then, presses get lost, and
//  every step counts.
class PretendSafari : public SafariGame{
public:
    struct Failed{ std::string text; };
    enum class Where{ GATE, START, SPOT, ELSEWHERE };

    PretendSafari(const SafariSpot& spot, unsigned seed, int trouble, int money, int steps, int way, int shiny_after)
        : where(Where::GATE)
        , m_spot(spot)
        , m_random(seed)
        , m_trouble(trouble)
        , m_all_steps(steps)
        , m_way(way)
        , m_shiny_after(shiny_after)
        , m_money(money)
        , m_steps(steps)
        , m_at(spot.tile)
    {}

    virtual std::optional<HuntTile> look(const std::string& map, HuntTile expected) override{
        HuntTile at{4, 6};
        std::string on = SAFARI_GATE_MAP;
        if (where == Where::START){
            at = SAFARI_START;
            on = SAFARI_START_MAP;
        }else if (where == Where::SPOT){
            at = m_at;
            on = m_spot.map;
        }else if (where == Where::ELSEWHERE){
            return std::nullopt;
        }
        if (map != on || std::abs(at.x - expected.x) > 4 || std::abs(at.y - expected.y) > 4 || chance(m_trouble / 2)){
            return std::nullopt;
        }
        return at;
    }
    virtual SafariEvent unclear() override{
        return where == Where::GATE ? SafariEvent::OVER : SafariEvent::DONE;
    }
    virtual bool join() override{
        if (where != Where::GATE){
            throw Failed{"Joined from inside"};
        }
        if (m_money < 500){
            return false;
        }
        m_money -= 500;
        paid++;
        m_steps = m_all_steps;
        where = Where::START;
        return true;
    }
    virtual SafariEvent walk_in() override{
        if (where != Where::START){
            throw Failed{"The walk does not start where a game starts"};
        }
        if (m_steps < m_way){
            return over();
        }
        m_steps -= m_way;
        where = Where::SPOT;
        m_at = m_spot.arrive;
        return wild(20);
    }
    virtual SafariEvent step(DpadPosition direction) override{
        if (where != Where::SPOT){
            throw Failed{"A step from elsewhere"};
        }
        if (chance(m_trouble)){
            return SafariEvent::DONE;
        }
        return move(direction);
    }
    virtual SafariEvent hunt(bool leftright) override{
        if (where != Where::SPOT || !(m_at == m_spot.tile)){
            throw Failed{"The hunt is not at its tile"};
        }
        if (tries > 0 && leftright == m_leftright){
            throw Failed{"The same turns twice in a row"};
        }
        m_leftright = leftright;
        tries++;
        if (!m_spot.fishing && chance(m_trouble)){
            static const DpadPosition SIDES[] = {DPAD_UP, DPAD_DOWN, DPAD_LEFT, DPAD_RIGHT};
            const SafariEvent event = move(SIDES[m_random() % 4]);
            if (event != SafariEvent::DONE){
                return event;
            }
        }
        return wild(97);
    }
    virtual void log(const std::string&) override{}
    [[noreturn]] virtual void fail(const std::string& text) override{
        throw Failed{text};
    }
    [[noreturn]] virtual void fail_setup(const std::string& text) override{
        throw Failed{"Setup: " + text};
    }

    Where where;
    int paid = 0;
    int battles = 0;
    int tries = 0;

private:
    bool chance(int percent){
        return (int)(m_random() % 100) < percent;
    }
    SafariEvent over(){
        where = Where::GATE;
        tries = 0;
        return SafariEvent::OVER;
    }
    SafariEvent wild(int percent){
        if (!chance(percent)){
            return SafariEvent::DONE;
        }
        battles++;
        return battles == m_shiny_after ? SafariEvent::SHINY : SafariEvent::BATTLE;
    }
    SafariEvent move(DpadPosition direction){
        m_at = m_at.next(direction);
        return --m_steps <= 0 ? over() : SafariEvent::DONE;
    }

private:
    const SafariSpot& m_spot;
    std::minstd_rand m_random;
    const int m_trouble;        //  Percent.
    const int m_all_steps;
    const int m_way;            //  The steps of the way in.
    const int m_shiny_after;    //  Battles. 0: never.
    int m_money;
    int m_steps;
    HuntTile m_at;
    bool m_leftright = false;
};


class Test_SafariSpots : public UnitTest{
public:
    Test_SafariSpots()
        : UnitTest("PokemonFRLG::SafariSpots")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        for (const SafariSpot& spot : safari_spots()){
            scope.throw_if_cancelled();
            const std::string error = test_spot(logger, spot);
            if (!error.empty()){
                return spot.name + ": " + error;
            }
        }
        //  The gate house, and the start of a game.
        for (int y = 4; y <= 7; y++){
            for (int x = 3; x <= 5; x++){
                const std::string error = test_picture(SAFARI_GATE_MAP, {x, y});
                if (!error.empty()){
                    return error;
                }
            }
        }
        const std::string error = test_picture(SAFARI_START_MAP, SAFARI_START);
        if (!error.empty()){
            return error;
        }
        return true;
    }

private:
    static std::string test_spot(Logger& logger, const SafariSpot& spot){
        //  The odds of both games.
        for (const bool leafgreen : {false, true}){
            double sum = 0;
            for (const HuntSpecies& entry : safari_species(spot, leafgreen)){
                sum += entry.chance;
            }
            if (std::abs(sum - 1) > 1e-9){
                return "the odds add up to " + std::to_string(sum);
            }
            const double per_hour = safari_per_hour(spot, leafgreen);
            if (spot.fishing ? per_hour != 0 : (per_hour < 100 || per_hour > 212)){
                return std::to_string(per_hour) + " an hour";
            }
        }

        //  The way there.
        const StoryScript& script = autostory_routes();
        const std::vector<const StoryStep*> route = safari_route(script, spot);
        StoryTile end;
        int steps = 0;
        bool surf = false;
        bool first = true;
        for (const StoryStep* step : route){
            switch (step->type){
            case StepType::WALK:{
                const StoryLeg& leg = script.leg(step->leg);
                if (first){
                    const StoryTile start = story_leg_start_tile(script, leg);
                    if (start.map != SAFARI_START_MAP || start.x != SAFARI_START.x || start.y != SAFARI_START.y){
                        return "the way starts on " + start.words();
                    }
                    first = false;
                }
                for (uint16_t r = 0; r < leg.run_count; r++){
                    steps += script.leg_runs(leg)[r].count;
                }
                end = story_leg_end_tile(script, leg);
                break;
            }
            case StepType::TALK_YES:
                if (std::string(step->label) != "Surf"){
                    return std::string("the way has a question: ") + step->label;
                }
                surf = true;
                break;
            case StepType::WAIT:
                break;
            default:
                return std::string("the way has a step that the program does not know: ") + step->label;
            }
        }
        if (!end.known || end.map != spot.map || end.x != spot.arrive.x || end.y != spot.arrive.y){
            return "the way ends on " + end.words();
        }
        if (surf != spot.surf){
            return surf ? "the way needs Surf" : "the way needs no Surf";
        }
        if (steps < 1 || steps > 200){
            return "the way has " + std::to_string(steps) + " steps";
        }

        //  From there straight on, and a tile around it: the picture tells.
        const int dx = spot.tile.x - spot.arrive.x;
        const int dy = spot.tile.y - spot.arrive.y;
        if (dy != 0 || std::abs(dx) > 2 || (spot.fishing && dx != 0)){
            return "the hunt is not straight on";
        }
        for (int y = -1; y <= 1; y++){
            for (int x = -3; x <= 3; x++){
                const std::string error = test_picture(spot.map, {spot.tile.x + x, spot.tile.y + y});
                if (!error.empty()){
                    return error;
                }
            }
        }

        //  The hunt, whatever goes wrong: with few steps a game, so that it has
        //  to join again.
        int most_games = 0;
        for (const int trouble : {0, 5, 20}){
            for (unsigned seed = 1; seed <= 50; seed++){
                PretendSafari game(spot, seed, trouble, 500 * 6 + 499, steps + 12, steps, trouble == 0 ? 500 : 2000);
                SafariHunt hunt(game, spot, 4);
                try{
                    const SafariEnd ended = hunt.run();
                    if (hunt.games() != game.paid || game.paid > 4){
                        return std::to_string(game.paid) + " games paid, " + std::to_string(hunt.games()) + " counted";
                    }
                    if (ended == SafariEnd::NOT_JOINED || (ended == SafariEnd::ALL_GAMES && game.paid != 4)){
                        return "ended after " + std::to_string(game.paid) + " games";
                    }
                    if (trouble == 0 && (ended != SafariEnd::SHINY || game.paid != 1 || game.battles != 500)){
                        return "without trouble: " + std::to_string(game.paid) + " games, " + std::to_string(game.battles) + " battles";
                    }
                    most_games = std::max(most_games, game.paid);
                }catch (const PretendSafari::Failed& failed){
                    if (trouble == 0 || (trouble < 20 && failed.text.rfind("Setup: ", 0) != 0)){
                        return "trouble " + std::to_string(trouble) + ", seed " + std::to_string(seed) + ": " + failed.text;
                    }
                }
            }
        }
        logger.log(
            spot.name + ": " + std::to_string(steps) + " steps, " + std::to_string((int)safari_per_hour(spot, false)) +
            " an hour. FireRed: " + hunt_species_text(safari_species(spot, false)) +
            ". LeafGreen: " + hunt_species_text(safari_species(spot, true)) + "."
        );
        if (!spot.fishing && most_games < 2){
            return "the test never joined a second game";
        }

        //  No money left.
        {
            PretendSafari game(spot, 1, 0, 499, 600, steps, 10);
            SafariHunt hunt(game, spot, 4);
            if (hunt.run() != SafariEnd::NOT_JOINED || hunt.games() != 0){
                return "a game without 500";
            }
        }
        //  Started in a game that is on: nothing is paid for that one.
        for (const PretendSafari::Where where : {PretendSafari::Where::START, PretendSafari::Where::SPOT}){
            PretendSafari game(spot, 1, 0, 0, 600, steps, 10);
            game.where = where;
            SafariHunt hunt(game, spot, 4);
            if (hunt.run() != SafariEnd::SHINY || hunt.games() != 0){
                return "a game that was on already";
            }
        }
        //  Started somewhere else.
        {
            PretendSafari game(spot, 1, 0, 5000, 600, steps, 10);
            game.where = PretendSafari::Where::ELSEWHERE;
            SafariHunt hunt(game, spot, 4);
            try{
                hunt.run();
                return "a hunt from elsewhere";
            }catch (const PretendSafari::Failed& failed){
                if (failed.text.rfind("Setup: ", 0) != 0){
                    return "from elsewhere: " + failed.text;
                }
            }
        }
        return "";
    }

    //  The picture of this tile, as the map data has it, is found again, and not
    //  on the other maps of the hunt.
    static std::string test_picture(const std::string& map, HuntTile tile){
        int16_t cells[AutoStoryPlace::CELLS_X * AutoStoryPlace::CELLS_Y];
        if (!AutoStoryPlace::view_from(cells, map, tile.x, tile.y)){
            return "no map data of " + map;
        }
        AutoStoryScroll::Screen screen;
        for (int y = 0; y < AutoStoryScroll::SCREEN_HEIGHT; y++){
            for (int x = 0; x < AutoStoryScroll::SCREEN_WIDTH; x++){
                const int16_t cell = cells[
                    y / AutoStoryPlace::CELL_PIXELS * AutoStoryPlace::CELLS_X + x / AutoStoryPlace::CELL_PIXELS
                ];
                screen.pixels[y * AutoStoryScroll::SCREEN_WIDTH + x] = (uint8_t)std::max<int>(0, cell);
            }
        }
        const AutoStoryPlace::Place found = AutoStoryPlace::find_place(screen, map, tile.x + 1, tile.y - 1);
        if (!found.clear || found.x != -1 || found.y != 1){
            return tile.words() + " of " + map + " is not found: " + found.summary();
        }
        //  (Not the gate house: of so small a room there is little to compare. The
        //  program also looks for the black around it.)
        std::vector<std::pair<std::string, HuntTile>> others{{SAFARI_START_MAP, SAFARI_START}};
        for (const SafariSpot& spot : safari_spots()){
            others.emplace_back(spot.map, spot.tile);
        }
        for (const std::pair<std::string, HuntTile>& other : others){
            if (other.first == map){
                continue;
            }
            if (AutoStoryPlace::find_place(screen, other.first, other.second.x, other.second.y).clear){
                return tile.words() + " of " + map + " is also found on " + other.first;
            }
        }
        return "";
    }
};

}

void add_tests_SafariSpots(UnitTestDatabase& database){
    database.add<Test_SafariSpots>();
}



}
}
}
