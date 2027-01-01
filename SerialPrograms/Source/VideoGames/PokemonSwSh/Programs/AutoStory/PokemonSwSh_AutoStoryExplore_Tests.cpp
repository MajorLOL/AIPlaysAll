/*  PokemonSwSh AutoStory: tests: walks without a route
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  They play on worlds that are drawn with letters below.
 *
 */

#include <algorithm>
#include <cmath>
#include <format>
#include <functional>
#include <numbers>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "PokemonSwSh_AutoStoryExplore.h"
#include "PokemonSwSh_AutoStoryLearnedWays.h"
#include "PokemonSwSh_AutoStory_MadeUpGame.h"
#include "PokemonSwSh_AutoStory_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using namespace StoryTests;


namespace{


//  A world of letters, each half a second of walking wide:
//      #   a wall
//      S   where the player starts
//      D W a door: the picture goes black, or white
//      1 2 two doors that lead to each other
//      L l a ladder and its upper end: a wall that takes A. Also B b, E e, F f, G g,
//          H h, J j, K k and M m
//      n   someone who stands there and talks when the player presses A
//      T   a trainer sees the player here
//      !   a scene starts here
//      ?   someone asks something here, each time
//      o   a hole that cannot be seen
//      p   a platform. A fall ends on the P of the last one
//      ~   grass with wild Pokemon
//      w   a wild Pokemon that does not let the player run
class World : public MadeUpGame{
public:
    static constexpr double TILE = 500;

    World(CancellableScope& scope, std::vector<std::string> map)
        : MadeUpGame(scope)
        , m_map(std::move(map))
    {
        like_a_console();
        for (size_t row = 0; row < m_map.size(); row++){
            for (size_t column = 0; column < m_map[row].size(); column++){
                if (m_map[row][column] == 'S'){
                    m_start_row = (int)row;
                    m_start_column = (int)column;
                }
            }
        }
        for (size_t row = 0; row < m_map.size(); row++){
            for (size_t column = 0; column < m_map[row].size(); column++){
                if (is_wall(m_map[row][column])){
                    const double right = x_of(column);
                    const double up = y_of(row);
                    walls.push_back({right - TILE / 2, up - TILE / 2, right + TILE / 2, up + TILE / 2});
                }
            }
        }
        on_step = [this]{ enter(tile_at(x, y)); };
        talk = [this]{ press_a_at_something(); };
    }

    StoryResult explore(const std::string& args){
        const JsonValue json = parse_json(args);
        return explore_story(*this, read_story_explore(json.to_object_throw()));
    }

    virtual bool is_english() const override{
        return english;
    }
    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        const Showing before = showing;
        const Milliseconds pressed = time();
        MadeUpGame::press(button, hold, release);
        if (before == Showing::X_MENU && showing == Showing::WORLD){
            m_menu_fades_until = pressed + menu_fades_for;
        }
        asked_with_a += m_asks && before == Showing::TEXT && button == BUTTON_A;
        if (showing == Showing::WORLD){
            m_asks = false;
            if (std::exchange(m_trainer, false)){
                start_battle(2);
            }
        }
    }

    virtual StoryScreen read_screen() override{
        return showing == Showing::WORLD && time() < m_menu_fades_until
            ? StoryScreen{.fade = StoryFade::WHITE}
            : MadeUpGame::read_screen();
    }

    double seconds() const{
        return (double)time().count() / 1000;
    }
    bool logged(const std::string& text) const{
        return std::any_of(lines.begin(), lines.end(), [&](const std::string& line){ return line.find(text) != std::string::npos; });
    }
    //  The area of a letter.
    Area area_of(char letter, const std::string& name) const{
        Area ret{1e9, 1e9, -1e9, -1e9, name};
        for (size_t row = 0; row < m_map.size(); row++){
            for (size_t column = 0; column < m_map[row].size(); column++){
                if (m_map[row][column] == letter){
                    ret.x0 = std::min(ret.x0, x_of(column) - TILE / 2);
                    ret.x1 = std::max(ret.x1, x_of(column) + TILE / 2);
                    ret.y0 = std::min(ret.y0, y_of(row) - TILE / 2);
                    ret.y1 = std::max(ret.y1, y_of(row) + TILE / 2);
                }
            }
        }
        return ret;
    }
    char tile() const{
        return tile_at(x, y);
    }

    bool english = true;
    size_t falls = 0;
    size_t doors = 0;
    size_t trainers = 0;
    size_t scenes = 0;
    size_t talks = 0;
    size_t climbs = 0;
    //  The letters of them.
    std::string climbed;
    size_t wild = 0;
    size_t asked = 0;
    size_t asked_with_a = 0;
    //  The X menu that is closed fades out, this long after the button.
    Milliseconds menu_fades_for = 0ms;

private:
    static bool is_wall(char tile){
        return tile == '#' || tile == 'n' || is_ladder(tile);
    }
    static bool is_ladder(char tile){
        return std::string("LBEFGHJKMlbefghjkm").find(tile) != std::string::npos;
    }
    double x_of(size_t column) const{
        return ((int)column - m_start_column) * TILE;
    }
    double y_of(size_t row) const{
        return (m_start_row - (int)row) * TILE;
    }
    char tile_at(double at_x, double at_y) const{
        const int column = m_start_column + (int)std::lround(at_x / TILE);
        const int row = m_start_row - (int)std::lround(at_y / TILE);
        return row < 0 || row >= (int)m_map.size() || column < 0 || column >= (int)m_map[(size_t)row].size()
            ? '#'
            : m_map[(size_t)row][(size_t)column];
    }
    //  Next to the tile with this letter.
    void go_next_to(char letter){
        for (size_t row = 0; row < m_map.size(); row++){
            const size_t column = m_map[row].find(letter);
            if (column == std::string::npos){
                continue;
            }
            for (const auto& [right, up] : {std::pair(0, 1), std::pair(0, -1), std::pair(1, 0), std::pair(-1, 0)}){
                const double to_x = x_of(column) + right * TILE;
                const double to_y = y_of(row) + up * TILE;
                if (!is_wall(tile_at(to_x, to_y))){
                    x = to_x;
                    y = to_y;
                    return;
                }
            }
        }
    }
    void fade(Showing what){
        start({.x0 = 0, .y0 = 0, .x1 = 0, .y1 = 0, .what = what});
    }

    void enter(char tile){
        const std::pair<int, int> at((int)std::lround(x / TILE), (int)std::lround(y / TILE));
        if (time() - m_last_step > 100ms){
            m_walks_since = time();
        }
        m_last_step = time();
        switch (tile){
        case 'D':
            fade(Showing::FADE);
            break;
        case 'W':
            fade(Showing::WHITE_FADE);
            break;
        case '1':
        case '2':
            doors++;
            go_next_to(tile == '1' ? '2' : '1');
            fade(Showing::WHITE_FADE);
            break;
        case 'T':
            if (m_used.insert(at).second){
                trainers++;
                m_trainer = true;
                start_text(2);
            }
            break;
        case '!':
            if (m_used.insert(at).second){
                scenes++;
                start_text(4);
            }
            break;
        case '?':
            if (m_asked_at != at){
                asked++;
                m_asks = true;
                start_text(1);
            }
            break;
        case 'p':
        case 'P':{
            const size_t row = (size_t)(m_start_row - at.second);
            const size_t spot = m_map[row].find('P');
            m_platform = spot == std::string::npos ? std::pair(x, y) : std::pair(x_of(spot), y_of(row));
            break;
        }
        case 'o':
            falls++;
            x = m_platform.first;
            y = m_platform.second;
            fade(Showing::FADE);
            break;
        case '~':
            //  Not in the first moment of a walk.
            if (time() - m_walks_since > 150ms && random() < 0.03){
                wild++;
                start_battle(0);
            }
            break;
        case 'w':
            if (m_used.insert(at).second){
                wild++;
                start_battle(2);
            }
            break;
        default:
            break;
        }
        m_asked_at = at;
    }
    void press_a_at_something(){
        const double radians = facing * std::numbers::pi / 180;
        const char tile = tile_at(x + std::sin(radians) * TILE / 2, y + std::cos(radians) * TILE / 2);
        if (tile == 'n'){
            talks++;
            start_text(2);
        }else if (is_ladder(tile)){
            climbs++;
            climbed += tile;
            go_next_to((char)(tile ^ 0x20));
            climbs_until = time() + 2500ms;
        }
    }

    const std::vector<std::string> m_map;
    int m_start_row = 0;
    int m_start_column = 0;
    std::pair<double, double> m_platform{0, 0};
    std::set<std::pair<int, int>> m_used;
    std::pair<int, int> m_asked_at{0, 0};
    Milliseconds m_walks_since = 0ms;
    Milliseconds m_last_step = 0ms;
    Milliseconds m_menu_fades_until = 0ms;
    bool m_trainer = false;
    bool m_asks = false;
};


bool failed(const UnitTestResult& result){
    return result.result != UnitTestResult::PASSED;
}

//  And the map that it drew.
std::string log_of(World& world){
    std::string ret = std::format(" (after {:.0f} s, at {:.0f}, {:.0f}):\n", world.seconds(), world.x, world.y);
    for (const std::string& line : world.lines){
        ret += "    " + line + "\n";
    }
    const std::string learned = world.load_learned_ways();
    return ret + learned.substr(0, learned.find("\"way\""));
}

//  Empty: as expected. Else what is wrong, with the log.
std::string check_world(World& world, const std::string& args, const std::string& code, char last_tile){
    const StoryResult result = world.explore(args);
    std::string wrong;
    if (code_of(result) != code){
        wrong = std::format("{} instead of {}", text_of(result), code);
    }else if (last_tile != 0 && world.tile() != last_tile){
        wrong = std::format("it ended at '{}' instead of '{}'", world.tile(), last_tile);
    }
    return wrong.empty() ? "" : wrong + log_of(world);
}

//  With the args on the made-up world as it is, and with several amounts of noise
//  in its walks.
UnitTestResult check_ways(
    CancellableScope& scope, const std::vector<std::string>& map, const std::string& args, char last_tile,
    const std::function<std::string(World& world)>& check = nullptr
){
    for (uint32_t seed = 0; seed < 5; seed++){
        World world(scope, map);
        world.noise = seed == 0 ? 0 : 1;
        world.seed = seed * 7919 + 1;
        std::string wrong = check_world(world, args, "done", last_tile);
        if (wrong.empty() && check){
            wrong = check(world);
            wrong += wrong.empty() ? "" : log_of(world);
        }
        if (!wrong.empty()){
            return std::format("seed {}: {}", seed, wrong);
        }
    }
    return true;
}


const std::vector<std::string> CORRIDOR{
    "##########",
    "#######D##",
    "####    ##",
    "####  ####",
    "####  ####",
    "####  ####",
    "####S ####",
    "##########",
};

UnitTestResult check_hints(CancellableScope& scope){
    struct Case{
        const char* name;
        const char* hints;
    };
    for (const Case& test : {
        Case{"right", R"({"toward": 0, "ms": 2000}, {"toward": 90, "ms": 1500})"},
        Case{"up to a wall", R"({"toward": 0, "until": "wall"}, {"toward": 90, "until": "wall"})"},
        Case{"too short", R"({"toward": 0, "ms": 800}, {"toward": 90, "ms": 500})"},
        Case{"too long", R"({"toward": 0, "ms": 4000}, {"toward": 90, "ms": 3000})"},
        Case{"far too long", R"({"toward": 0, "ms": 12000}, {"toward": 90, "ms": 1500})"},
        Case{"with one that is wrong", R"({"toward": 0, "ms": 2000}, {"toward": 270, "ms": 6000}, {"toward": 90, "ms": 1500})"},
        Case{"with a ladder that is not there", R"({"toward": 0, "ms": 2000}, {"toward": 270, "until": "ladder"}, {"toward": 90, "ms": 1500})"},
        Case{"only the first", R"({"toward": 0, "ms": 2000})"},
        Case{"all wrong", R"({"toward": 180, "ms": 6000})"},
    }){
        const UnitTestResult result = check_ways(
            scope, CORRIDOR, std::format(R"({{"id": "a", "hints": [{}], "end": "fade_black"}})", test.hints), 'D'
        );
        if (failed(result)){
            return std::format("{}: {}", test.name, result.message);
        }
    }
    return true;
}


//  The way in is at the bottom, and most of its ways are dead ends.
const std::vector<std::string> MAZE{
    "#####################",
    "#       #     #    D#",
    "# ##### # ### # #####",
    "# #   # # #   #     #",
    "# # # # # # ####### #",
    "#   # #   # #       #",
    "##### ##### # ##### #",
    "#     #     #     # #",
    "# ##### ####### # # #",
    "#   #         # #   #",
    "### # ### ### # #####",
    "#     #S    #       #",
    "#####################",
};

UnitTestResult check_maze(CancellableScope& scope){
    return check_ways(
        scope, MAZE,
        R"({"id": "maze", "hints": [{"toward": 0, "ms": 5000}, {"toward": 90, "until": "wall"}], "end": "fade_black", "limit_s": 3600})", 'D'
    );
}

//  With this much noise in such narrow ways, the way that worked does not always
//  work again. So only the run without noise has to be faster.
UnitTestResult check_second_run(CancellableScope& scope){
    const std::string args =
        R"({"id": "maze", "hints": [{"toward": 0, "ms": 5000}, {"toward": 90, "until": "wall"}], "end": "fade_black", "limit_s": 3600})";
    for (uint32_t seed = 0; seed < 5; seed++){
        World first(scope, MAZE);
        first.noise = seed == 0 ? 0 : 1;
        first.seed = seed + 1;
        std::string wrong = check_world(first, args, "done", 'D');
        if (!wrong.empty()){
            return "the first run: " + wrong;
        }
        if (!first.logged("as the legs of a plan: [[")){
            return "the way that worked is not told";
        }
        World second(scope, MAZE);
        second.noise = first.noise;
        second.seed = seed + 100;
        second.save_learned_ways(first.load_learned_ways());
        wrong = check_world(second, args, "done", 'D');
        if (!wrong.empty()){
            return "the second run: " + wrong;
        }
        if (seed == 0 && second.seconds() > 0.6 * first.seconds()){
            return std::format("the first run took {:.0f} s, and the second one {:.0f} s", first.seconds(), second.seconds());
        }
        //  A file that cannot be read is as good as none.
        World broken(scope, MAZE);
        broken.save_learned_ways(first.load_learned_ways().substr(0, 500));
        wrong = check_world(broken, args, "done", 'D');
        if (!wrong.empty()){
            return "with a broken file: " + wrong;
        }
    }
    return true;
}

//  The way that worked is closed now, and there is another one.
UnitTestResult check_way_closed(CancellableScope& scope){
    const std::vector<std::string> open{
        "############",
        "#    D     #",
        "# ######## #",
        "# ######## #",
        "# ######## #",
        "#    S     #",
        "############",
    };
    std::vector<std::string> closed = open;
    closed[3] = "########## #";
    const std::string args =
        R"({"id": "a", "hints": [{"toward": 270, "until": "wall"}, {"toward": 0, "until": "wall"}, {"toward": 90, "ms": 2000}], "end": "fade_black"})";
    World first(scope, open);
    std::string wrong = check_world(first, args, "done", 'D');
    if (!wrong.empty()){
        return wrong;
    }
    World second(scope, closed);
    second.save_learned_ways(first.load_learned_ways());
    wrong = check_world(second, args, "done", 'D');
    if (!wrong.empty()){
        return wrong;
    }
    return second.logged("the way that worked is closed here") ? UnitTestResult(true) : UnitTestResult("it did not see that the way is closed");
}


UnitTestResult check_wild_battles(CancellableScope& scope){
    const std::vector<std::string> map{
        "###############",
        "#############D#",
        "#~~~~~~~~~~~~~#",
        "#~~~~~~~~~~~~~#",
        "#~~############",
        "#~~############",
        "#~~############",
        "#S ############",
        "###############",
    };
    return check_ways(
        scope, map,
        R"({"id": "a", "hints": [{"toward": 0, "ms": 3000}, {"toward": 90, "ms": 6000}], "end": "fade_black"})", 'D',
        [](World& world) -> std::string{
            if (world.wild == 0){
                return "no wild battle came";
            }
            return world.fled == world.wild && world.moves_used.empty()
                ? ""
                : std::format("{} wild battles, and ran from {}", world.wild, world.fled);
        }
    );
}

UnitTestResult check_trainers(CancellableScope& scope){
    const std::vector<std::string> map{
        "############",
        "#    T    D#",
        "# ##########",
        "#T##########",
        "# ##########",
        "#S##########",
        "############",
    };
    //  All of them are on the way to the door.
    UnitTestResult result = check_ways(
        scope, map,
        R"({"id": "a", "hints": [{"toward": 0, "until": "wall"}, {"toward": 90, "until": "wall"}], "end": "fade_black"})", 'D',
        [](World& world) -> std::string{ return world.trainers == 2 && !world.moves_used.empty() ? "" : "not both trainers were fought"; }
    );
    if (failed(result)){
        return result;
    }
    for (const size_t count : {1, 2}){
        result = check_ways(
            scope, map,
            std::format(
                R"({{"id": "a", "hints": [{{"toward": 0, "until": "wall"}}, {{"toward": 90, "until": "wall"}}], "end": "battle", "count": {}}})", count
            ), 'T',
            [=](World& world) -> std::string{
                return world.trainers == count ? "" : std::format("{} battles instead of {}", world.trainers, count);
            }
        );
        if (failed(result)){
            return result;
        }
    }

    World lost(scope, map);
    lost.loses = true;
    lost.shows_texts = true;
    const std::string wrong = check_world(
        lost, R"({"id": "a", "hints": [{"toward": 0, "until": "wall"}], "end": "fade_black"})", "battle_lost", 0
    );
    if (!wrong.empty()){
        return "a lost battle: " + wrong;
    }
    return lost.load_learned_ways().empty() ? UnitTestResult("what it learned before the battle is gone") : UnitTestResult(true);
}

UnitTestResult check_scenes(CancellableScope& scope){
    //  Someone stands in the way who talks after A, and who does not count. At
    //  the way in, the player is asked whether they want to leave.
    const std::vector<std::string> map{
        "############",
        "#   n     !#",
        "# #   ######",
        "# ##########",
        "# ##########",
        "#!##########",
        "# ##########",
        "# ##########",
        "# ##########",
        "# ##########",
        "#S##########",
        "#?##########",
        "############",
    };
    for (const size_t count : {1, 2}){
        const UnitTestResult result = check_ways(
            scope, map,
            std::format(
                R"({{"id": "a", "hints": [{{"toward": 0, "until": "wall"}}, {{"toward": 90, "until": "wall"}}], "end": "scene", "count": {}}})", count
            ), '!',
            [=](World& world) -> std::string{
                if (world.scenes != count){
                    return std::format("{} scenes instead of {}", world.scenes, count);
                }
                //  With noise the player can get past without coming that close.
                return count == 2 && world.noise == 0 && world.talks == 0 ? "the one in the way was not asked" : "";
            }
        );
        if (failed(result)){
            return result;
        }
    }

    //  Back at the way in: B, and it is no scene.
    World back(scope, map);
    const std::string wrong = check_world(
        back, R"({"id": "a", "hints": [{"toward": 0, "ms": 2900}, {"toward": 180, "until": "wall"}], "end": "scene", "count": 2, "limit_s": 900})", "done", '!'
    );
    if (!wrong.empty()){
        return "back at the way in: " + wrong;
    }
    if (back.asked == 0){
        return "the player did not come back to the way in";
    }
    return back.asked_with_a == 0 ? UnitTestResult(true) : UnitTestResult("it said yes to leaving");
}

UnitTestResult check_ladder(CancellableScope& scope){
    const std::vector<std::string> map{
        "#############",
        "########   D#",
        "######## ####",
        "#   #### ####",
        "# # ####l####",
        "# ####L######",
        "# ####  #####",
        "#       #####",
        "# ###########",
        "#S###########",
        "#############",
    };
    UnitTestResult result = check_ways(
        scope, map,
        R"({"id": "a", "hints": [
            {"toward": 0, "ms": 1000}, {"toward": 90, "until": "wall"}, {"toward": 0, "until": "ladder"},
            {"toward": 0, "until": "wall"}, {"toward": 90, "ms": 1500}
        ], "end": "fade_black"})", 'D',
        [](World& world) -> std::string{ return world.climbs == 1 ? "" : std::format("climbed {} times", world.climbs); }
    );
    if (failed(result)){
        return result;
    }
    //  Nobody told it about the ladder, and the next run knows it.
    const std::string args = R"({"id": "a", "hints": [{"toward": 0, "ms": 1000}, {"toward": 90, "ms": 2500}], "end": "fade_black", "limit_s": 1800})";
    World first(scope, map);
    std::string wrong = check_world(first, args, "done", 'D');
    if (!wrong.empty()){
        return wrong;
    }
    World second(scope, map);
    second.save_learned_ways(first.load_learned_ways());
    wrong = check_world(second, args, "done", 'D');
    if (!wrong.empty()){
        return wrong;
    }
    return second.climbs == 1 && second.seconds() < first.seconds()
        ? UnitTestResult(true)
        : UnitTestResult(std::format(
            "the first run took {:.0f} s. The second run climbed {} times and took {:.0f} s", first.seconds(), second.climbs, second.seconds()
        ) + log_of(second));
}

//  As the story does it: each try starts with what the ones before learned. At 'x'
//  someone stands in the way, but only in the first try. Every try has to get to the
//  last search, and one of them to the scene.
UnitTestResult check_tries(
    CancellableScope& scope, const std::vector<std::string>& map, const std::vector<std::string>& searches,
    uint32_t seeds, size_t most
){
    for (uint32_t seed = 0; seed < seeds; seed++){
        std::string learned;
        std::string told = std::format("seed {}:", seed);
        bool done = false;
        for (uint32_t c = 0; c < most && !done; c++){
            std::vector<std::string> now = map;
            for (std::string& row : now){
                std::replace(row.begin(), row.end(), 'x', c == 0 ? 'n' : ' ');
            }
            World world(scope, now);
            world.noise = seed == 0 ? 0 : 1;
            world.seed = 100 * seed + c + 1;
            world.save_learned_ways(learned);
            size_t index = 0;
            StoryResult result;
            while (index < searches.size() && !result){
                result = world.explore(searches[index]);
                index++;
            }
            told += std::format(" try {} ended in search {} after the ladders '{}'.", c + 1, index, world.climbed);
            done = !result;
            if (index < searches.size() || (!done && c + 1 == most)){
                return told + log_of(world);
            }
            learned = world.load_learned_ways();
        }
    }
    return true;
}

//  A wrong turn of the last search is no fault of the ladders before it.
UnitTestResult check_chain_of_ladders(CancellableScope& scope){
    const std::vector<std::string> map{
        "#########################",
        "#!         x            #",
        "######################m##",
        "#########################",
        "##M######################",
        "#                       #",
        "#                       #",
        "######################l##",
        "#########################",
        "############L############",
        "#                       #",
        "#                       #",
        "##k######################",
        "#########################",
        "####K####################",
        "#                       #",
        "#                     S #",
        "#########################",
    };
    const std::string west = R"("hints": [{"toward": 270, "until": "wall"}, {"toward": 0, "until": "ladder", "ms": 3000}], "end": "hints"})";
    return check_tries(scope, map, {
        R"({"id": "first", )" + west,
        R"({"id": "second", "hints": [{"toward": 90, "ms": 3000}, {"toward": 0, "until": "ladder", "ms": 3000}], "end": "hints"})",
        R"({"id": "third", )" + west,
        R"({"id": "last", "hints": [{"toward": 270, "ms": 4000}], "end": "scene", "limit_s": 300})",
    }, 2, 8);
}

//  The wrong ladders K and M lead to a closed ledge, with no way on and a ladder back. Not
//  one of the searches for a ladder takes that one, and a few tries are enough.
UnitTestResult check_wrong_ladders_in_chain(CancellableScope& scope){
    const std::vector<std::string> map{
        "#################",
        "#!              #",
        "##############g##",
        "#################",
        "###########M##G##",
        "#               #",
        "#               #",
        "##f##############",
        "#################",
        "##F##############",
        "#               #",
        "#               #",
        "##############e##",
        "#################",
        "##########K###E##",
        "#               #",
        "#               #",
        "##b##############",
        "#################",
        "##B##############",
        "#               #",
        "#               #",
        "##############l##",
        "#################",
        "##############L##",
        "#               #",
        "# S             #",
        "#################",
        "#       #       #",
        "#       #       #",
        "###k#######m#####",
        "#################",
    };
    const size_t LADDERS = 5;
    for (uint32_t seed = 0; seed < 4; seed++){
        std::string learned;
        std::string told = std::format("seed {}:", seed);
        bool done = false;
        for (uint32_t c = 0; c < 5 && !done; c++){
            World world(scope, map);
            world.noise = seed == 0 ? 0 : 1;
            world.seed = 1000 * seed + c + 1;
            world.save_learned_ways(learned);
            StoryResult result;
            for (size_t index = 0; index < LADDERS && !result; index++){
                result = world.explore(std::format(
                    R"({{"id": "s{}", "hints": [{{"toward": {}, "ms": 4000}}, {{"toward": 0, "until": "ladder", "ms": 3000}}], "end": "hints", "limit_s": 900}})",
                    index, index % 2 == 0 ? 90 : 270
                ));
            }
            told += std::format(" try {} took the ladders '{}'.", c + 1, world.climbed);
            if (std::any_of(world.climbed.begin(), world.climbed.end(), [](char tile){ return tile >= 'a' && tile <= 'z'; })){
                return told + " That is back down." + log_of(world);
            }
            if (!result){
                result = world.explore(R"({"id": "last", "hints": [{"toward": 270, "ms": 4000}], "end": "scene", "limit_s": 900})");
                done = !result;
            }
            if (!done && c == 4){
                return told + log_of(world);
            }
            learned = world.load_learned_ways();
        }
    }
    return true;
}

UnitTestResult check_someone_before_ladder(CancellableScope& scope){
    //  All of the ways to the ladder are closed in the first try.
    const std::vector<std::string> map{
        "###########",
        "###l     !#",
        "###########",
        "######L####",
        "######x####",
        "######x####",
        "######x####",
        "######x####",
        "#         #",
        "#    S    #",
        "###########",
    };
    std::string learned;
    for (const bool someone : {true, false}){
        std::vector<std::string> now = map;
        for (std::string& row : now){
            std::replace(row.begin(), row.end(), 'x', someone ? 'n' : ' ');
        }
        World world(scope, now);
        world.save_learned_ways(learned);
        const StoryResult result = world.explore(
            R"({"id": "ladder", "hints": [{"toward": 0, "until": "ladder", "ms": 3000}], "end": "hints", "limit_s": 300})"
        );
        if (someone != (result && result->code == "way_not_found")){
            return std::format("{} {}", someone ? "with someone there:" : "the next try:", result ? result->code : "a ladder");
        }
        learned = world.load_learned_ways();
    }
    return true;
}

//  The one that leads on is never given up for the other one.
UnitTestResult check_two_ladders(CancellableScope& scope){
    const std::vector<std::string> searches{
        R"({"id": "first", "hints": [{"toward": 270, "until": "wall"}, {"toward": 0, "until": "ladder", "ms": 3000}], "end": "hints"})",
        R"({"id": "last", "hints": [{"toward": 270, "ms": 4000}], "end": "scene", "limit_s": 300})",
    };
    for (const char* wall : {"#####L#K#################", "####K##L#################"}){
        const UnitTestResult result = check_tries(scope, {
            "#########################",
            "#!       x            ###",
            "#####################l###",
            "#########################",
            "#######   ###############",
            "#######   ###############",
            "########k################",
            "#########################",
            wall,
            "#                       #",
            "#                     S #",
            "#########################",
        }, searches, 2, 8);
        if (failed(result)){
            return result;
        }
    }
    return true;
}

//  Right above where the player comes up, but not the way back down.
UnitTestResult check_ladder_at_start(CancellableScope& scope){
    return check_tries(scope, {
        "#########################",
        "#!                    ###",
        "#####################l###",
        "#########################",
        "######L##################",
        "#                       #",
        "######k##################",
        "#########################",
        "######K##################",
        "#                       #",
        "#     S                 #",
        "#########################",
    }, {
        R"({"id": "first", "hints": [{"toward": 0, "until": "ladder", "ms": 1000}], "end": "hints"})",
        R"({"id": "second", "hints": [{"toward": 90, "ms": 2500}, {"toward": 0, "until": "ladder", "ms": 3000}], "end": "hints"})",
        R"({"id": "last", "hints": [{"toward": 270, "ms": 4000}], "end": "scene", "limit_s": 300})",
    }, 4, 4);
}

//  Tiles of a floor, some of which give way.
UnitTestResult check_holes(CancellableScope& scope){
    const std::vector<std::string> map{
        "############",
        "############",
        "##ppppPppp##",
        "##ooooo  o##",
        "##ooooo  o##",
        "##o      o##",
        "##o      o##",
        "##o  ooooo##",
        "##o  ooooo##",
        "##ppPppppp##",
        "##        ##",
        "##oooo  oo##",
        "##oooo  oo##",
        "##pppppPpp##",
        "##    S   ##",
        "############",
    };
    const std::string args =
        R"({"id": "a", "hints": [
            {"toward": 0, "ms": 2300, "platform": true}, {"toward": 0, "ms": 3500, "platform": true}, {"toward": 0, "until": "wall"}
        ], "end": "hints", "holes": true, "limit_s": 1800})";
    size_t falls = 0;
    size_t falls_again = 0;
    for (uint32_t seed = 0; seed < 5; seed++){
        World first(scope, map);
        first.noise = seed == 0 ? 0 : 1;
        first.seed = seed * 31 + 1;
        std::string wrong = check_world(first, args, "done", 0);
        if (!wrong.empty()){
            return wrong;
        }
        if (first.falls == 0){
            return "it did not fall";
        }
        World second(scope, map);
        second.noise = first.noise;
        second.seed = seed + 50;
        second.save_learned_ways(first.load_learned_ways());
        wrong = check_world(second, args, "done", 0);
        if (!wrong.empty()){
            return wrong;
        }
        falls += first.falls;
        falls_again += second.falls;
    }
    return falls_again * 3 < falls
        ? UnitTestResult(true)
        : UnitTestResult(std::format("it fell {} times, and {} times when it knew the holes", falls, falls_again));
}

//  Someone says something about every fall.
UnitTestResult check_text_after_fall(CancellableScope& scope){
    class Announced : public World{
    public:
        using World::World;
    protected:
        virtual void pass(Milliseconds duration) override{
            World::pass(duration);
            if (m_told < falls && showing == Showing::WORLD){
                m_told = falls;
                start_text(1);
            }
        }
    private:
        size_t m_told = 0;
    };
    const std::vector<std::string> map{
        "#########",
        "###   ###",
        "###!!!###",
        "###   ###",
        "#oo   oo#",
        "#oo ooo #",
        "#oo ooo #",
        "#   ooo #",
        "#   pPp #",
        "#    S  #",
        "#########",
    };
    const std::string args =
        R"({"id": "a", "hints": [{"toward": 0, "ms": 600, "platform": true}, {"toward": 0, "ms": 2000}, {"toward": 0, "until": "wall"}],
            "end": "scene", "holes": true, "limit_s": 1800})";
    Announced world(scope, map);
    const std::string wrong = check_world(world, args, "done", 0);
    if (!wrong.empty()){
        return wrong;
    }
    if (world.falls == 0 || world.scenes != 1){
        return std::format("it fell {} times and saw {} scenes", world.falls, world.scenes) + log_of(world);
    }
    return true;
}

//  What a step after the search finds out about the door that it ended at.
UnitTestResult check_wrong_end(CancellableScope& scope){
    const std::vector<std::string> map{
        "################",
        "###1########W###",
        "#              #",
        "#S##############",
        "################",
        "#####     ######",
        "#####     ######",
        "#######2########",
        "################",
    };
    const std::string args =
        R"({"id": "a", "hints": [{"toward": 0, "ms": 500}, {"toward": 90, "ms": 500}, {"toward": 0, "until": "wall"}], "end": "fade_white", "limit_s": 1200})";
    World first(scope, map);
    std::string wrong = check_world(first, args, "done", 0);
    if (!wrong.empty() || first.y > 0){
        return "the first door is not the wrong one: " + wrong + log_of(first);
    }
    if (!remember_wrong_story_door(first) || remember_wrong_story_door(first)){
        return "the wrong door was not remembered once";
    }
    World second(scope, map);
    second.save_learned_ways(first.load_learned_ways());
    wrong = check_world(second, args, "done", 'W');
    if (!wrong.empty()){
        return wrong;
    }
    //  And the way to the right one is known now.
    World third(scope, map);
    third.save_learned_ways(second.load_learned_ways());
    wrong = check_world(third, args, "done", 'W');
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}

//  Without a banner: the save screen says where the player is.
UnitTestResult check_area_by_place(CancellableScope& scope){
    class Moved : public World{
    public:
        using World::World;
        virtual std::string read_save_place() override{
            place = scenes > 0 || m_there ? "Route 8" : "Hammerlocke";
            return World::read_save_place();
        }
        bool m_there = false;
    };
    const std::vector<std::string> map{
        "#########",
        "#      !#",
        "#      !#",
        "#S #    #",
        "#########",
    };
    const std::string args =
        R"({"id": "a", "hints": [{"toward": 90, "ms": 5000}], "end": "area", "area": "Route 8"})";
    Moved world(scope, map);
    std::string wrong = check_world(world, args, "done", 0);
    if (!wrong.empty() || world.scenes != 1){
        return "after a scene: " + wrong + log_of(world);
    }
    Moved there(scope, map);
    there.m_there = true;
    wrong = check_world(there, args, "done", 'S');
    if (!wrong.empty() || there.load_learned_ways().find("\"toward\"") != std::string::npos){
        return "there already: " + wrong + log_of(there);
    }
    return true;
}

//  Doors that were not there: the map goes, and nothing else.
UnitTestResult check_too_many_doors(CancellableScope& scope){
    World world(scope, CORRIDOR);
    StoryLearnedWay learned;
    learned.hints = "0 0 wall; 90 0 wall; ";
    for (int level = 1; level <= 250; level++){
        learned.terrain.add_link({.from = {.x = 0, .y = 300}, .degrees = 90, .press = false, .to = {.level = level, .x = 0, .y = 300}});
    }
    learned.wrong_doors = {StoryPlace{.x = 9000, .y = 9000}};
    world.save_learned_ways(write_learned_way("", "a", learned));
    const std::string wrong = check_world(
        world, R"({"id": "a", "hints": [{"toward": 0, "until": "wall"}, {"toward": 90, "until": "wall"}], "end": "fade_black"})", "done", 'D'
    );
    if (!wrong.empty()){
        return wrong;
    }
    const std::optional<StoryLearnedWay> kept = read_learned_way(world.load_learned_ways(), "a", learned.hints);
    return kept && kept->terrain.links().empty() && kept->terrain.walked_cells() > 5 && kept->wrong_doors == learned.wrong_doors
        ? UnitTestResult(true)
        : UnitTestResult("not as expected: " + world.load_learned_ways());
}

//  The only door is the right one, but a step after it failed and blamed it.
UnitTestResult check_blamed_door(CancellableScope& scope){
    const std::vector<std::string> map{
        "##########",
        "###1######",
        "#       ##",
        "#   S   ##",
        "##########",
        "#####   ##",
        "#####   ##",
        "######2###",
        "##########",
    };
    //  With time to try all of the room, and without.
    for (const char* limit : {"1200", "60"}){
        const std::string args =
            std::format(R"({{"id": "a", "hints": [{{"toward": 0, "until": "wall"}}], "end": "fade_white", "limit_s": {}}})", limit);
        World first(scope, map);
        std::string wrong = check_world(first, args, "done", 0);
        if (!wrong.empty() || !remember_wrong_story_door(first)){
            return "the door was not remembered: " + wrong;
        }
        std::string learned = first.load_learned_ways();
        bool found = false;
        size_t tries = 0;
        for (; tries < 2 && !found; tries++){
            World again(scope, map);
            again.save_learned_ways(learned);
            found = !again.explore(args) && again.y < 0;
            learned = again.load_learned_ways();
            if (again.doors > 20){
                return std::format("in and out of it {} times", again.doors) + log_of(again);
            }
        }
        if (!found){
            return std::format("with {} s: the only door stays a wrong one", limit);
        }
    }

    //  The search after it came to its end, so the door was right.
    World later(scope, map);
    later.explore(R"({"id": "a", "hints": [{"toward": 0, "until": "wall"}], "end": "fade_white"})");
    const std::string wrong = check_world(later, R"({"id": "b", "hints": [{"toward": 90, "until": "wall"}], "end": "hints"})", "done", 0);
    return !wrong.empty() || remember_wrong_story_door(later)
        ? UnitTestResult("a door is blamed after the next search: " + wrong)
        : UnitTestResult(true);
}

//  The right door is further along the same street, and not all of the time is
//  spent at the wrong one.
UnitTestResult check_past_wrong_door(CancellableScope& scope){
    const std::vector<std::string> map{
        "################################",
        "#######1###################W####",
        "#                              #",
        "#S##############################",
        "################################",
        "#####     ######################",
        "#####     ######################",
        "#######2########################",
        "################################",
    };
    const std::string args =
        R"({"id": "a", "hints": [{"toward": 0, "ms": 500}, {"toward": 90, "ms": 3000}, {"toward": 0, "until": "wall"}], "end": "fade_white", "limit_s": 600})";
    World first(scope, map);
    std::string wrong = check_world(first, args, "done", 0);
    if (!wrong.empty() || first.y > 0 || !remember_wrong_story_door(first)){
        return "the first door is not the wrong one: " + wrong + log_of(first);
    }
    for (uint32_t seed = 0; seed < 5; seed++){
        World second(scope, map);
        second.noise = seed == 0 ? 0 : 1;
        second.seed = seed * 7919 + 1;
        second.save_learned_ways(first.load_learned_ways());
        wrong = check_world(second, args, "done", 'W');
        if (!wrong.empty() || second.doors > 12){
            return std::format("seed {}: {} times through the wrong door and back. {}", seed, second.doors, wrong) + log_of(second);
        }
    }
    return true;
}

//  A door that was a wrong one before, and now the player is where the search was
//  meant to lead. They stay there.
UnitTestResult check_wrong_door_is_right(CancellableScope& scope){
    const std::vector<std::string> map{
        "##########",
        "###1######",
        "#       ##",
        "#   S   ##",
        "##########",
        "#####   ##",
        "#####   ##",
        "######2###",
        "##########",
    };
    const std::string args = R"({"id": "a", "hints": [{"toward": 0, "until": "wall"}], "end": "fade_white"})";
    World first(scope, map);
    const std::string wrong = check_world(first, args, "done", 0);
    if (!wrong.empty() || !remember_wrong_story_door(first)){
        return "the door was not remembered: " + wrong;
    }
    World second(scope, map);
    second.save_learned_ways(first.load_learned_ways());
    const JsonValue json = parse_json(args);
    StoryExplore explore = read_story_explore(json.to_object_throw());
    explore.arrived = [&]{ return second.y < 0; };
    if (const StoryResult result = explore_story(second, explore)){
        return text_of(result) + log_of(second);
    }
    if (second.y > 0 || second.doors != 1){
        return std::format("through the door {} times, and out again", second.doors) + log_of(second);
    }
    //  The game itself said so: no later step makes it a wrong one.
    return remember_wrong_story_door(second) ? UnitTestResult("the right door is a wrong one again") : UnitTestResult(true);
}

//  The way that worked ends at another door now.
UnitTestResult check_other_door_on_the_way(CancellableScope& scope){
    std::vector<std::string> map{
        "############",
        "#    D     #",
        "# ######## #",
        "# ######## #",
        "# ######## #",
        "#    S     #",
        "############",
    };
    const std::string args =
        R"({"id": "a", "hints": [{"toward": 270, "until": "wall"}, {"toward": 0, "until": "wall"}, {"toward": 90, "ms": 2000}], "end": "fade_black"})";
    World first(scope, map);
    std::string wrong = check_world(first, args, "done", 'D');
    if (!wrong.empty()){
        return wrong;
    }
    map[3][1] = 'D';
    World second(scope, map);
    second.save_learned_ways(first.load_learned_ways());
    wrong = check_world(second, args, "done", 'D');
    if (!wrong.empty() || second.x > -1500 || !remember_wrong_story_door(second)){
        return "the other door was not remembered: " + wrong + log_of(second);
    }
    map[3][1] = ' ';
    World third(scope, map);
    third.save_learned_ways(second.load_learned_ways());
    wrong = check_world(third, args, "done", 'D');
    return third.logged("was a wrong one before") ? UnitTestResult("the wrong door is the right one" + log_of(third)) : wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}

//  The first hint is a small step away from where the scene is.
UnitTestResult check_scene_behind_start(CancellableScope& scope){
    const std::vector<std::string> map{
        "##############",
        "############!#",
        "############ #",
        "############ #",
        "############ #",
        "#S           #",
        "# ############",
        "##############",
    };
    return check_ways(
        scope, map,
        R"({"id": "a", "hints": [{"toward": 180, "ms": 500}, {"toward": 90, "ms": 5500}, {"toward": 0, "until": "wall"}], "end": "scene"})", '!'
    );
}

//  The menu that a look at the save screen or the step before it closed is no door
//  and no hole.
UnitTestResult check_menu_fades(CancellableScope& scope){
    for (const Milliseconds time : {700ms, 1000ms, 1200ms}){
        World area(scope, {
            "###############",
            "#       rrrrrr#",
            "#       rrrrrr#",
            "#S ############",
            "###############",
        });
        area.menu_fades_for = time;
        area.place = "Hammerlocke";
        area.areas = {area.area_of('r', "Route 8")};
        std::string wrong = check_world(
            area, R"({"id": "a", "hints": [{"toward": 0, "ms": 500}, {"toward": 90, "ms": 5000}], "end": "area", "area": "Route 8"})", "done", 'r'
        );
        if (!wrong.empty() || area.logged("through a door")){
            return std::format("{} ms, a door: {}", time.count(), wrong) + log_of(area);
        }

        World holes(scope, {
            "#######",
            "#     #",
            "#     #",
            "#     #",
            "#  S  #",
            "#######",
        });
        holes.menu_fades_for = time;
        //  As the step before it does.
        holes.press(BUTTON_X, 80ms, 500ms);
        holes.press(BUTTON_B, 80ms, 500ms);
        wrong = check_world(holes, R"({"id": "a", "hints": [{"toward": 0, "until": "wall"}], "end": "hints", "holes": true})", "done", 0);
        if (!wrong.empty() || holes.logged("fell through the floor")){
            return std::format("{} ms, a hole: {}", time.count(), wrong) + log_of(holes);
        }
    }
    return true;
}

//  A wild Pokemon that has to be fought is no trainer.
UnitTestResult check_wild_is_no_trainer(CancellableScope& scope){
    const std::vector<std::string> map{
        "#######",
        "#    T#",
        "# #####",
        "#w#####",
        "# #####",
        "#S#####",
        "#######",
    };
    const std::string args = R"({"id": "a", "hints": [{"toward": 0, "until": "wall"}, {"toward": 90, "until": "wall"}], "end": "battle"})";
    UnitTestResult result = check_ways(scope, map, args, 'T', [](World& world) -> std::string{
        return world.wild == 1 && !world.moves_used.empty() ? "" : "the wild Pokemon was not fought";
    });
    if (failed(result)){
        return result;
    }

    //  Its menu comes late: weather and abilities first.
    class Late : public World{
    public:
        using World::World;
        virtual StoryScreen read_screen() override{
            if (showing != Showing::BATTLE || !moves_used.empty()){
                m_since = time();
            }else if (time() - m_since < 24s){
                return StoryScreen{.dialog = StoryDialog::BLACK};
            }
            return World::read_screen();
        }
    private:
        Milliseconds m_since = 0ms;
    };
    std::vector<std::string> grass = map;
    grass[3] = "#~#####";
    grass[2] = "#~#####";
    grass[4] = "#~#####";
    for (uint32_t seed = 1; seed < 20; seed++){
        Late world(scope, grass);
        world.seed = seed;
        const std::string wrong = check_world(world, args, "done", 'T');
        if (!wrong.empty()){
            return "a late menu: " + wrong;
        }
        if (world.wild > 0){
            return true;
        }
    }
    return "no wild battle came";
}

UnitTestResult check_wrong_door(CancellableScope& scope){
    const std::vector<std::string> map{
        "################",
        "###1########D###",
        "#              #",
        "#S##############",
        "################",
        "#####     ######",
        "#####     ######",
        "#######2########",
        "################",
    };
    return check_ways(
        scope, map,
        R"({"id": "a", "hints": [{"toward": 0, "ms": 500}, {"toward": 90, "ms": 1000}, {"toward": 0, "ms": 600}, {"toward": 90, "ms": 4500}], "end": "fade_black", "limit_s": 1200})",
        'D'
    );
}

UnitTestResult check_no_way(CancellableScope& scope){
    const std::vector<std::string> map{
        "##########",
        "#      ###",
        "# ####   #",
        "# S#######",
        "##########",
    };
    const std::string args = R"({"id": "a", "hints": [{"toward": 0, "ms": 1000}, {"toward": 90, "ms": 9000}], "end": "fade_black"})";
    //  It tried all of it, so the map is of no use for the next attempt.
    World world(scope, map);
    const StoryResult result = world.explore(args);
    if (!result || result->code != "way_not_found" || result->learned || result->repeats){
        return std::format("no way: {}", text_of(result));
    }
    if (!world.logged("Skipping it") || result->detail.find("1 of 2 hints were followed, not 2") == std::string::npos){
        return std::format("it does not say how far it came: {}", text_of(result));
    }
    if (world.load_learned_ways().find('#') != std::string::npos){
        return std::format("it kept a map without a way: {}", world.load_learned_ways());
    }

    //  The limit holds on open ground. What it learned until then is kept.
    World open(scope, {"S"});
    open.walls.clear();
    const StoryResult limit = open.explore(R"({"id": "a", "hints": [{"toward": 0, "ms": 1000}], "end": "scene", "limit_s": 60})");
    if (!limit || limit->code != "way_not_found" || !limit->learned || open.seconds() < 60 || open.seconds() > 80){
        return std::format("open ground: {} after {:.0f} s", text_of(limit), open.seconds());
    }
    return open.load_learned_ways().find("...") == std::string::npos
        ? UnitTestResult("what it learned is gone")
        : UnitTestResult(true);
}

//  Someone stood in the only way, and left.
UnitTestResult check_way_opens(CancellableScope& scope){
    class Opens : public World{
    public:
        using World::World;
    protected:
        virtual void pass(Milliseconds duration) override{
            World::pass(duration);
            if (seconds() > 90){
                std::erase_if(walls, [](const Wall& wall){ return wall.x0 < 100 && wall.x1 > -100 && wall.y0 > 1200 && wall.y0 < 1300; });
            }
        }
    };
    Opens world(scope, {
        "#####",
        "##D##",
        "## ##",
        "#####",
        "#   #",
        "#   #",
        "# S #",
        "#####",
    });
    const std::string wrong = check_world(world, R"({"id": "a", "hints": [{"toward": 0, "ms": 2500}], "end": "fade_black"})", "done", 'D');
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}

UnitTestResult check_area(CancellableScope& scope){
    const std::vector<std::string> map{
        "###############",
        "#       rrrrrr#",
        "#       rrrrrr#",
        "#  ############",
        "#  ############",
        "#aa############",
        "#S ############",
        "###############",
    };
    const std::string args =
        R"({"id": "a", "hints": [{"toward": 0, "until": "wall"}, {"toward": 90, "ms": 4000}], "end": "area", "area": "Route 8"})";
    for (const bool english : {true, false}){
        for (const char* name : {"Route 8", "Route 6"}){
            World world(scope, map);
            world.english = english;
            //  The first one is where the way starts.
            world.areas = {world.area_of('S', "Hammerlocke"), world.area_of('r', name)};
            world.load();
            //  In another language any other area is taken for it.
            const bool found = !english || std::string(name) == "Route 8";
            const std::string wrong = check_world(world, args, found ? "done" : "way_not_found", found ? 'r' : (char)0);
            if (!wrong.empty()){
                return std::format("{}, {}: {}", english ? "English" : "another language", name, wrong);
            }
        }
    }
    return true;
}

UnitTestResult check_hints_as_the_end(CancellableScope& scope){
    //  Without the door at the end.
    std::vector<std::string> map = CORRIDOR;
    map[1] = "##########";
    const UnitTestResult result = check_ways(
        scope, map, R"({"id": "a", "hints": [{"toward": 0, "until": "wall"}], "end": "hints"})", 0,
        [](World& world) -> std::string{ return world.y > 1500 ? "" : std::format("it stopped at {:.0f}", world.y); }
    );
    if (failed(result)){
        return result;
    }
    World world(scope, map);
    const std::string wrong = check_world(
        world, R"({"id": "a", "hints": [{"toward": 270, "until": "ladder"}], "end": "hints", "limit_s": 400})", "way_not_found", 0
    );
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}

//  The camera turns along, and battles put it behind the player.
UnitTestResult check_free_camera(CancellableScope& scope){
    const std::vector<std::string> map{
        "####################",
        "#~~~~~~~~~~~~~~~~~D#",
        "#~~~~~~~~~~~~~~~~~~#",
        "#~~~##~~~~~~~~~~~~~#",
        "#~~~##~~~~~~~~~~~~~#",
        "#~~~~~~~~~~~~~~~~~~#",
        "#S~~~~~~~~~~~~~~~~~#",
        "####################",
    };
    for (uint32_t seed = 1; seed < 6; seed++){
        World world(scope, map);
        world.free_camera = true;
        world.seed = seed;
        const std::string wrong = check_world(
            world,
            R"({"id": "a", "hints": [{"toward": 90, "ms": 4000}, {"toward": 0, "until": "wall"}, {"toward": 90, "until": "wall"}],
                "end": "fade_black", "free_camera": true, "limit_s": 1200})",
            "done", 'D'
        );
        if (!wrong.empty()){
            return wrong;
        }
    }
    return true;
}


//
//  The names on the banners
//

UnitTestResult check_area_names(CancellableScope&){
    std::string wrong;
    struct Name{
        const char* read;
        const char* name;
        bool same;
    };
    for (const Name& test : {
        Name{"Route 8", "Route 8", true}, Name{"Route B", "Route 8", true}, Name{"Rout e 8", "Route 8", true},
        Name{"Route 9", "Route 8", false}, Name{"Route 10", "Route 1", false}, Name{"Route IO", "Route 10", true},
        Name{"Stow-on-5ide", "Stow-on-Side", true}, Name{"Stowon-Side", "Stow-on-Side", true},
        Name{"Motostoke Riverbank", "Motostoke", false}, Name{"Motostoke", "Motostoke Riverbank", false},
        Name{"Hammerlocke Hills", "Hammerlocke", false}, Name{"", "Route 8", false}, Name{"Circhester", "Spikemuth", false},
    }){
        if (is_area_name(test.read, test.name) != test.same){
            wrong += std::format("\"{}\" {} \"{}\"\n", test.read, test.same ? "is not" : "is", test.name);
        }
    }

    const std::optional<std::string> folder = frames_folder("area_banner");
    if (!folder){
        return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
    }
    for (const std::string& file : files_in(*folder)){
        const std::string text = read_story_area_name(load_test_image(*folder + file));
        std::string name;
        for (const auto& [start, area] : {
            std::pair("bridge", "Bridge Field"), std::pair("dusty", "Dusty Bowl"),
            std::pair("motostoke", "Motostoke Riverbank"), std::pair("north", "North Lake Miloch"),
            std::pair("stony", "Stony Wilderness"), std::pair("wedgehurst", "Wedgehurst"),
        }){
            if (file.starts_with(start)){
                name = area;
            }
        }
        if (name.empty() ? !text.empty() : !is_area_name(text, name)){
            wrong += std::format("{}: \"{}\"\n", file, text);
        }
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}


}   //  namespace


void add_tests_AutoStoryExplore(UnitTestDatabase& database){
    database.add<Test>("search: right and wrong hints", check_hints);
    database.add<Test>("search: a maze with dead ends", check_maze);
    database.add<Test>("search: the second run is faster", check_second_run);
    database.add<Test>("search: the way that worked is closed", check_way_closed);
    database.add<Test>("search: wild battles on the way", check_wild_battles);
    database.add<Test>("search: trainers on the way and as the end", check_trainers);
    database.add<Test>("search: scenes and people who talk", check_scenes);
    database.add<Test>("search: a ladder", check_ladder);
    database.add<Test>("search: a chain of ladders", check_chain_of_ladders);
    database.add<Test>("search: wrong ladders in a chain", check_wrong_ladders_in_chain);
    database.add<Test>("search: someone in front of a ladder", check_someone_before_ladder);
    database.add<Test>("search: two ladders close together", check_two_ladders);
    database.add<Test>("search: a ladder right at the start", check_ladder_at_start);
    database.add<Test>("search: holes in the floor", check_holes);
    database.add<Test>("search: a door that leads elsewhere", check_wrong_door);
    database.add<Test>("search: a text after a fall", check_text_after_fall);
    database.add<Test>("search: a door that was the wrong end", check_wrong_end);
    database.add<Test>("search: the only door, blamed", check_blamed_door);
    database.add<Test>("search: on past a wrong door", check_past_wrong_door);
    database.add<Test>("search: a wrong door that is the right one", check_wrong_door_is_right);
    database.add<Test>("search: another door on the way that worked", check_other_door_on_the_way);
    database.add<Test>("search: a scene behind the start", check_scene_behind_start);
    database.add<Test>("search: the menu that fades out", check_menu_fades);
    database.add<Test>("search: a wild battle is no trainer", check_wild_is_no_trainer);
    database.add<Test>("search: an area by its name on the save screen", check_area_by_place);
    database.add<Test>("search: too many doors on the map", check_too_many_doors);
    database.add<Test>("search: no way", check_no_way);
    database.add<Test>("search: a way that opens", check_way_opens);
    database.add<Test>("search: the name of an area as the end", check_area);
    database.add<Test>("search: the hints as the end", check_hints_as_the_end);
    database.add<Test>("search: a free camera", check_free_camera);
    database.add<Test>("search: the names on the banners of areas", check_area_names);
}



}
}
}
