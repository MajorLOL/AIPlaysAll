/*  Pokemon RSE Autostory Picture Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <iterator>
#include <string>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryPlace.h"
#include "PokemonRSE_AutoStoryMapsData.h"
#include "PokemonRSE_AutoStoryMapsDataRS.h"
#include "PokemonRSE_AutoStoryPicture_Tests.h"
#include "PokemonRSE_AutoStoryRuntime.h"
#include "PokemonRSE_AutoStoryScenes.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


namespace{

namespace AutoStoryPlace = PokemonFRLG::AutoStoryPlace;
using AutoStoryScroll::Screen;
using PokemonFRLG::AutoStoryMaps::MapSet;
using PokemonFRLG::AutoStoryMaps::Map;

struct Game{
    const char* name;
    const MapSet& maps;
};
const Game GAMES[] = {
    {"Ruby and Sapphire", AutoStoryMapsDataRS::MAP_SET},
    {"Emerald", AutoStoryMapsData::MAP_SET},
};
struct Spot{
    const char* map;
    int x;
    int y;
};
std::string words(const Game& game, const Spot& spot){
    return std::string(game.name) + ", " + spot.map + " (" + std::to_string(spot.x) + ", " + std::to_string(spot.y) + ")";
}

double frames_at(double ms){
    return ms * 59.7275 / 1000;
}


//  FIELD: nothing but the same tile, over and over.
enum class Kind{ LAND, FIELD, SEA, CAVE };

//  A place of the game, drawn at any frame of it.
class Scenery{
public:
    bool sea = false;
    bool flowers = false;
    bool fog = false;
    bool field = false;
    bool person = false;        //  walks up and down on the left
    bool ash = false;           //  the whole picture changes all the time
    double light = 1;           //  0: black
    //  The player is on the way from the tile, so many pixels further right.
    int pixels = 0;

    Scenery(const Game& game, const Spot& spot, Kind kind)
        : sea(kind == Kind::SEA), flowers(kind == Kind::LAND || kind == Kind::SEA), fog(kind == Kind::CAVE), field(kind == Kind::FIELD)
        , m_game(game), m_spot(spot)
    {}

    //  How many of the 600 cells are sea. -1: no such map.
    int sea_cells() const{
        Cells cells;
        return read(cells, 0) ? (int)std::count_if(std::begin(cells), std::end(cells), is_sea) : -1;
    }

    Screen draw(int frame) const{
        Cells here, next;
        read(here, pixels / 16);
        read(next, pixels / 16 + 1);
        Screen screen;
        for (int y = 0; y < AutoStoryScroll::SCREEN_HEIGHT; y++){
            for (int x = 0; x < AutoStoryScroll::SCREEN_WIDTH; x++){
                screen.pixels[(size_t)y * AutoStoryScroll::SCREEN_WIDTH + (size_t)x] =
                    (uint8_t)std::clamp(pixel(here, next, x, y, frame), 0, 255);
            }
        }
        return screen;
    }

private:
    using Cells = int16_t[AutoStoryPlace::CELLS_X * AutoStoryPlace::CELLS_Y];

    //  The sea is that bright in both maps, and no land of these places is.
    static bool is_sea(int shade){
        return shade >= 109 && shade <= 114;
    }
    bool read(Cells& cells, int tiles) const{
        return AutoStoryPlace::view_from(m_game.maps, cells, m_spot.map, m_spot.x + tiles, m_spot.y);
    }
    //  A number that looks like chance, always the same for the same pixel.
    static int mixed(int a, int b, int c){
        uint32_t n = (uint32_t)a * 73856093u ^ (uint32_t)b * 19349663u ^ (uint32_t)c * 83492791u;
        n = (n ^ (n >> 13)) * 1274126177u;
        return (int)((n ^ (n >> 16)) & 0xffff);
    }

    int pixel(const Cells& here, const Cells& next, int x, int y, int frame) const{
        const int noise = mixed(x, y, frame) % 3 - 1;
        if (ash){
            return mixed(x, y, frame + 1) % 256;
        }
        //  The player.
        if (x >= 112 && x < 128 && y >= 56 && y < 88){
            return (int)(light * (y < 68 ? 60 : 190)) + noise;
        }
        //  Someone who walks: 16 x 32 pixels, a pixel a frame, legs that move.
        const int down = person ? std::abs(frame % 64 - 32) : 0;
        if (person && x >= 32 && x < 48 && y >= 48 + down && y < 80 + down){
            return (int)(light * ((y - down) < 64 ? 230 : (x + frame / 8 * 8) % 16 < 8 ? 30 : 120)) + noise;
        }

        //  The ground. A tile that is half off the screen is in the next view.
        const int across = x + pixels % 16;
        const Cells& cells = across < 224 ? here : next;
        const int in_view = across < 224 ? across : across - 16;
        const int shade = std::max<int>(0, cells[y / 8 * AutoStoryPlace::CELLS_X + in_view / 8]);
        const int world_x = x + pixels + m_spot.x * 16;
        const int world_y = y + m_spot.y * 16;
        int value = field ? 90 + mixed(world_x % 16, world_y % 16, 0) % 60 : shade + mixed(world_x, world_y, 0) % 25 - 12;
        if (sea && is_sea(shade)){
            //  Waves that move 2 pixels every 16 frames, the shore 3 frames
            //  after the sea (src/tileset_anim.c).
            const int step = (frame + 15 - (world_y / 8 % 2 == 0 ? 0 : 3)) / 16;
            value += (world_x + 2 * step) % 16 < 6 ? 30 : -12;
        }else if (flowers && mixed(world_x / 16, world_y / 16, 7) % 12 == 0){
            value += (world_x / 4 + frame / 16) % 2 == 0 ? 25 : -25;
        }
        if (fog){
            //  Over 64 pixels the same again, a pixel further every 4 frames;
            //  12/16 of it over 8/16 of the map.
            const int drift = (world_x + frame / 4) % 64;
            const int cloud = 60 + 2 * std::abs(drift - 32) + 2 * std::abs(world_y % 64 - 32) + mixed(drift, world_y % 64, 3) % 20;
            value = (value * 8 + cloud * 12) / 16;
        }
        return (int)(light * value) + noise;
    }

    const Game& m_game;
    const Spot m_spot;
};


const Spot SEA[] = {
    {"Route 109", 21, 23},          //  The boat to Slateport City.
    {"Dewford Town", 11, 9},        //  The boat to Dewford Town.
    {"Route 104", 12, 54},          //  Mr. Briney's house.
    {"Slateport City", 28, 13},
    {"Meteor Falls 1F 1R", 13, 18},
};
const Spot CAVES[] = {
    {"Rusturf Tunnel", 4, 10}, {"Rusturf Tunnel", 9, 5}, {"Rusturf Tunnel", 13, 5}, {"Rusturf Tunnel", 28, 13},
    {"Lavaridge Town Gym 1F", 5, 15},
};
const Spot LAND[] = {
    {"Rustboro City", 31, 10}, {"Route 101", 10, 10}, {"Petalburg Woods", 20, 25}, {"Mauville City", 22, 6},
};
const Spot FIELD = {"Route 101", 10, 10};


//  Looks at the picture as still_picture() does, every "interval" ms from
//  "start" on. Returns after how many ms it stood still, -1: not in "longest".
int still_after(double start, double longest, double interval, const std::function<Screen(double ms)>& picture){
    StillPicture still;
    for (double ms = 0; ms <= longest; ms += interval){
        if (still.add(picture(start + ms), WallClock(Milliseconds((int64_t)(start + ms))))){
            return (int)ms;
        }
    }
    return -1;
}


//  -------------------------------------------------- the map stands still or not

class Test_StoryStillPicture : public UnitTest{
public:
    Test_StoryStillPicture()
        : UnitTest("PokemonRSE::StillPicture - Sea, flowers, fog, people and the same tile everywhere")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope& scope) const override{
        for (const Game& game : GAMES){
            for (const Spot& spot : SEA){
                //  (Or it says nothing about a sea.)
                if (Scenery(game, spot, Kind::SEA).sea_cells() < 50){
                    return words(game, spot) + " has no sea.";
                }
                const std::string failed = check(game, spot, Kind::SEA, scope);
                if (!failed.empty()){
                    return failed;
                }
            }
            for (const Spot& spot : CAVES){
                const std::string failed = check(game, spot, Kind::CAVE, scope);
                if (!failed.empty()){
                    return failed;
                }
            }
            for (const Spot& spot : LAND){
                const std::string failed = check(game, spot, Kind::LAND, scope);
                if (!failed.empty()){
                    return failed;
                }
            }
            const std::string failed = check(game, FIELD, Kind::FIELD, scope);
            if (!failed.empty()){
                return failed;
            }
        }
        return true;
    }

private:
    static std::string check(const Game& game, const Spot& spot, Kind kind, CancellableScope& scope){
        Scenery scenery(game, spot, kind);
        if (scenery.sea_cells() < 0){
            return words(game, spot) + " is not in the map data.";
        }
        const double LONGEST = (double)STILL_AT_SEA.count();
        //  A video of 60, 30 and 20 pictures a second, from any moment on.
        for (double interval : {17., 34., 50.}){
            for (double start = 0; start < 268; start += 67){
                scope.throw_if_cancelled();
                scenery.person = true;
                if (still_after(start, LONGEST, interval, [&](double ms){ return scenery.draw((int)frames_at(ms)); }) < 0){
                    return words(game, spot) + ": the map stands still and was not seen to, every " +
                        std::to_string((int)interval) + " ms from " + std::to_string((int)start) + " ms on.";
                }
                if (start > 67){
                    continue;
                }
                //  The player walks and runs: 1 and 2 pixels a frame.
                for (int speed : {1, 2}){
                    Scenery moving = scenery;
                    const int after = still_after(start, LONGEST, interval, [&](double ms){
                        moving.pixels = (int)(frames_at(ms - start) * speed);
                        return moving.draw((int)frames_at(ms));
                    });
                    if (after >= 0){
                        return words(game, spot) + ": the map scrolls and was taken to stand still, " +
                            std::to_string(speed) + " pixels a frame, every " + std::to_string((int)interval) + " ms.";
                    }
                }
                //  A slow fade, 32 frames in 16 steps.
                Scenery fading = scenery;
                const int after = still_after(start, 480, interval, [&](double ms){
                    fading.light = 1 - std::floor(frames_at(ms - start) / 2) / 16;
                    return fading.draw((int)frames_at(ms));
                });
                if (after >= 0){
                    return words(game, spot) + ": a fade was taken to stand still, every " +
                        std::to_string((int)interval) + " ms.";
                }
            }
        }
        return "";
    }
};


//  ---------------------------------------------------------- when a scene is over

class Test_StorySceneEnd : public UnitTest{
public:
    Test_StorySceneEnd()
        : UnitTest("PokemonRSE::SceneClock - The end of a scene")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope& scope) const override{
        for (const Game& game : GAMES){
            auto check = [&](const Spot& spot, Kind kind, bool ash, double longest) -> std::string{
                scope.throw_if_cancelled();
                Scenery scenery(game, spot, kind);
                scenery.person = true;
                scenery.ash = ash;
                //  The last words at 4 seconds; then someone walks away, and the
                //  script lets the player go at 9 seconds.
                const End end = play(scenery, 4000, 9000, 0, 60000);
                if (end.kind != End::FREE || end.ms > 9000 + longest){
                    return words(game, spot) + ": the scene was over after 9.0 seconds, the program saw it after " +
                        std::to_string(end.ms / 1000) + "." + std::to_string(end.ms / 100 % 10) +
                        (end.kind == End::FREE ? "." : ", and not by START.");
                }
                return "";
            };
            for (const Spot& spot : SEA){
                const std::string failed = check(spot, Kind::SEA, false, 2000);
                if (!failed.empty()){
                    return failed;
                }
            }
            for (const Spot& spot : CAVES){
                const std::string failed = check(spot, Kind::CAVE, false, 2000);
                if (!failed.empty()){
                    return failed;
                }
            }
            for (const Spot& spot : LAND){
                std::string failed = check(spot, Kind::LAND, false, 2000);
                if (failed.empty()){
                    //  A picture that never stands still.
                    failed = check(spot, Kind::LAND, true, 4500);
                }
                if (!failed.empty()){
                    return failed;
                }
            }
        }

        //  A window that is not known waits for a button: given up after 15
        //  seconds, but not before the scene can be over.
        Scenery scenery(GAMES[0], LAND[0], Kind::LAND);
        End end = play(scenery, 1000, 100000, 0, 60000);
        if (end.kind != End::STUCK || end.ms < 16000 || end.ms > 18000){
            return "Nothing moved for 15 seconds, given up after " + std::to_string(end.ms) + " ms.";
        }
        end = play(scenery, 1000, 100000, 30000, 60000);
        if (end.kind != End::STUCK || end.ms < 30000 || end.ms > 32000){
            return "A scene of 30 seconds was given up after " + std::to_string(end.ms) + " ms.";
        }
        return true;
    }

private:
    struct End{
        enum Kind{ FREE, STUCK, TIME_OVER } kind;
        int ms;
    };
    //  play_scene() with the last words until "words_end", and the player free
    //  from "free" on.
    static End play(const Scenery& scenery, double words_end, double free, int min_time, double max_time){
        auto time = [](double ms){ return WallClock(Milliseconds((int64_t)ms)); };
        SceneClock clock(time(0), Milliseconds(min_time));
        double ms = 0;
        while (ms < max_time){
            if (ms < words_end){
                ms += 400;
                clock.busy(time(ms));
                continue;
            }
            const double LONGEST = (double)STILL_AT_SEA.count();
            const int after = still_after(ms, LONGEST, 34, [&](double at){ return scenery.draw((int)frames_at(at)); });
            ms += after < 0 ? LONGEST : after;
            clock.picture(after >= 0, time(ms));
            if (clock.try_start(time(ms))){
                //  START, and a look if the menu opens (player_is_free()).
                if (ms >= free){
                    return End{End::FREE, (int)ms};
                }
                ms += 950;
                if (clock.stuck(time(ms))){
                    return End{End::STUCK, (int)ms};
                }
                continue;
            }
            ms += 50;
        }
        return End{End::TIME_OVER, (int)ms};
    }
};


//  ------------------------------------------------------------- the place in fog

class Test_StoryPlaceInFog : public UnitTest{
public:
    Test_StoryPlaceInFog()
        : UnitTest("PokemonRSE::AutoStoryPlace - The tile in the fog of a cave")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope& scope) const override{
        for (const Game& game : GAMES){
            size_t foggy = 0;
            for (size_t c = 0; c < game.maps.map_count; c++){
                const Map& map = game.maps.maps[c];
                const std::string name = map.name;
                const bool has_fog = name == "Rusturf Tunnel" || name.starts_with("Lavaridge Town Gym");
                if (map.fog != has_fog){
                    return std::string(game.name) + ", " + name + (map.fog ? " has fog." : " has no fog.");
                }
                foggy += map.fog ? 1 : 0;
            }
            if (foggy != 3){
                return std::string(game.name) + ": fog in " + std::to_string(foggy) + " maps, not 3.";
            }
            for (const Spot& spot : CAVES){
                Scenery scenery(game, spot, Kind::CAVE);
                scenery.person = true;
                for (int frame : {0, 37, 90, 203}){
                    scope.throw_if_cancelled();
                    const Screen screen = scenery.draw(frame);
                    for (int off = -2; off <= 2; off++){
                        const AutoStoryPlace::Place place = AutoStoryPlace::find_place(
                            game.maps, screen, spot.map, spot.x + off, spot.y - off
                        );
                        if (!place.clear || place.x != -off || place.y != off){
                            return words(game, spot) + ", " + std::to_string(off) + " off: " + place.summary();
                        }
                    }
                    //  A text box covers the bottom: only the rows above it.
                    Screen covered = screen;
                    std::fill(covered.pixels.begin() + 112 * AutoStoryScroll::SCREEN_WIDTH, covered.pixels.end(), (uint8_t)250);
                    const AutoStoryPlace::Place above = AutoStoryPlace::find_place(
                        game.maps, covered, spot.map, spot.x, spot.y, 2, 112 / AutoStoryPlace::CELL_PIXELS
                    );
                    if (!above.clear || above.x != 0 || above.y != 0){
                        return words(game, spot) + ", with a text box: " + above.summary();
                    }
                }
            }
        }
        //  On the left edge of the Gym's lower floor. Three tiles further left,
        //  outside of the map, the walls stand in the same columns: that place
        //  fits as well, and nobody can stand there.
        for (int y : {6, 7, 8, 9}){
            const Spot spot{"Lavaridge Town Gym B1F", 0, y};
            const Scenery scenery(GAMES[0], spot, Kind::CAVE);
            for (int frame = 0; frame < 256; frame += 15){
                scope.throw_if_cancelled();
                const AutoStoryPlace::Place place = AutoStoryPlace::find_place(
                    GAMES[0].maps, scenery.draw(frame), spot.map, spot.x, spot.y
                );
                if (!place.clear || place.x != 0 || place.y != 0){
                    return words(GAMES[0], spot) + ", frame " + std::to_string(frame) + ": " + place.summary();
                }
            }
        }
        return true;
    }
};


}   //  namespace



void add_tests_auto_story_picture(UnitTestDatabase& database){
    database.add<Test_StoryStillPicture>();
    database.add<Test_StorySceneEnd>();
    database.add<Test_StoryPlaceInFog>();
}


}
}
}
