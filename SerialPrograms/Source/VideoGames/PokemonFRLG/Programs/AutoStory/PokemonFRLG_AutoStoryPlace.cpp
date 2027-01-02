/*  Pokemon FRLG Autostory Place
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <algorithm>
#include <cmath>
#include <vector>
#include "PokemonFRLG_AutoStoryMapsData.h"
#include "PokemonFRLG_AutoStoryPlace.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{
namespace AutoStoryPlace{


namespace{

using AutoStoryMaps::MapSet;
using AutoStoryMapsData::MAP_SET;

//  The player's tile is column 7 of the 15 on the screen, row 5 of the 11.
constexpr int LEFT_TILES = 7;
constexpr int UP_TILES = 5;

//  The cells the player covers (a sprite of 2 x 4 cells, with a margin).
constexpr int PLAYER_X0 = 13;
constexpr int PLAYER_X1 = 17;
constexpr int PLAYER_Y0 = 6;
constexpr int PLAYER_Y1 = 11;

//  The cells under the name of the map, which slides in over the top left of
//  the screen and stays for two seconds (pokefirered, src/map_name_popup.c:
//  16 x 3 cells, up to 24 x 3 with a floor behind the name).
constexpr int NAME_X1 = 24;
constexpr int NAME_Y1 = 3;

//  Whether that name is up: the white under its letters, 112 pixels wide, and
//  the dark line below it.
bool name_is_up(const AutoStoryScroll::Screen& screen){
    constexpr int LEFT = 10;
    constexpr int RIGHT = 118;
    auto mean_of_row = [&](int y){
        int sum = 0;
        for (int x = LEFT; x < RIGHT; x++){
            sum += screen.at(x, y);
        }
        return sum / (RIGHT - LEFT);
    };
    int darkest = 255;
    int brightest = 0;
    for (int y = 15; y < 18; y++){
        for (int x = LEFT; x < RIGHT; x++){
            const int pixel = screen.at(x, y);
            darkest = std::min(darkest, pixel);
            brightest = std::max(brightest, pixel);
        }
    }
    const int line = std::min({mean_of_row(19), mean_of_row(20), mean_of_row(21), mean_of_row(22)});
    return darkest >= 150 && brightest - darkest <= 50 && darkest - line >= 40;
}

//  Fewer cells than this known to the map data: not enough to tell.
constexpr int MIN_CELLS = 120;

//  A place that is right fits 0.83 to 0.98 on pictures of a capture card;
//  a picture that is not the map (a battle) at most 0.67.
constexpr double MIN_FIT = 0.80;
//  (In fog the cells that fit worst are left out: 0.94 to 1.00 where the player
//  stands in Rusturf Tunnel, in pictures drawn from the game's files with up to
//  four people on them.)
constexpr double MIN_FIT_IN_FOG = 0.85;
//  And every other place must be this much worse: ground that repeats fits
//  as well a few tiles further.
constexpr double MIN_GAP = 0.02;
constexpr double MIN_GAP_RATIO = 1.4;


int find_map(const MapSet& maps, const std::string& name){
    for (size_t i = 0; i < maps.map_count; i++){
        if (name == maps.maps[i].name){
            return (int)i;
        }
    }
    return -1;
}

//  A part of the world, "width" x "height" tiles with its top left at
//  (left, top) of the map: which of the shades each tile has, -1 not known.
struct Window{
    const MapSet& maps;
    int left;
    int top;
    int width;
    int height;
    std::vector<int32_t> tiles;

    Window(const MapSet& p_maps, int map, int p_left, int p_top, int p_width, int p_height)
        : maps(p_maps), left(p_left), top(p_top), width(p_width), height(p_height)
        , tiles((size_t)p_width * (size_t)p_height, -1)
    {
        //  The map and the ones that join on, the nearest first.
        struct Placed{
            int map;
            int x;
            int y;
        };
        std::vector<bool> seen(maps.map_count, false);
        std::vector<Placed> placed{{map, 0, 0}};
        seen[(size_t)map] = true;
        for (size_t i = 0; i < placed.size(); i++){
            const Placed at = placed[i];
            const AutoStoryMaps::Map& m = maps.maps[at.map];
            const int x0 = std::max(left, at.x);
            const int x1 = std::min(left + width, at.x + (int)m.width);
            const int y0 = std::max(top, at.y);
            const int y1 = std::min(top + height, at.y + (int)m.height);
            for (int y = y0; y < y1; y++){
                for (int x = x0; x < x1; x++){
                    int32_t& tile = tiles[(size_t)((y - top) * width + x - left)];
                    if (tile < 0){
                        tile = maps.tiles[m.first_tile + (size_t)((y - at.y) * (int)m.width + x - at.x)];
                    }
                }
            }
            for (size_t n = m.first_neighbor; n < (size_t)m.first_neighbor + m.neighbors; n++){
                const AutoStoryMaps::Neighbor& next = maps.neighbors[n];
                if (!seen[next.map]){
                    seen[next.map] = true;
                    placed.push_back({(int)next.map, at.x + next.x, at.y + next.y});
                }
            }
        }
    }

    //  Which of the shades the tile (x, y) has, -1 outside of the maps.
    int32_t tile(int x, int y) const{
        return tiles[(size_t)((y - top) * width + x - left)];
    }

    //  The brightness of a cell of the screen with the player on (x, y).
    int cell(int x, int y, int cell_x, int cell_y) const{
        //  (The first row of cells is the lower half of the first tiles.)
        const int down = cell_y + 1;
        const int tile_x = x - LEFT_TILES + cell_x / 2 - left;
        const int tile_y = y - UP_TILES + down / 2 - top;
        const int32_t tile = tiles[(size_t)(tile_y * width + tile_x)];
        return tile < 0 ? -1 : maps.shades[tile][(down % 2) * 2 + cell_x % 2];
    }
};

bool player_cell(int x, int y){
    return x >= PLAYER_X0 && x < PLAYER_X1 && y >= PLAYER_Y0 && y < PLAYER_Y1;
}
bool name_cell(int x, int y){
    return x < NAME_X1 && y < NAME_Y1;
}

//  How well the screen fits the map with the player on (x, y): the
//  correlation of the two, which does not mind a capture card that is
//  brighter or has more contrast. -1: too little to compare.
//  In fog, cells that have the same part of the fog over them are compared with
//  each other: each of these groups has a mean of its own. The fog leaves half
//  of the differences of the map and is not over people, so a single person
//  would spoil the fit: there the sixteenth of the cells that fits worst is
//  left out, as many as four people cover.
//  "name": the name of the map may be up, the cells under it do not count.
double fit(
    const double (&seen)[CELLS_X * CELLS_Y], const Window& window, int x, int y, bool fog, int rows, bool name
){
    constexpr int FOG_CELLS = AutoStoryScroll::FOG_PIXELS / CELL_PIXELS;
    struct Cell{
        double a;
        double b;
        int group;
        double off = 0;
    };
    Cell cells[CELLS_X * CELLS_Y];
    size_t all = 0;
    for (int cy = 0; cy < rows; cy++){
        for (int cx = 0; cx < CELLS_X; cx++){
            const int shade = player_cell(cx, cy) || (name && name_cell(cx, cy)) ? -1 : window.cell(x, y, cx, cy);
            if (shade >= 0){
                cells[all++] = {
                    seen[cy * CELLS_X + cx], (double)shade,
                    fog ? (cy % FOG_CELLS) * FOG_CELLS + cx % FOG_CELLS : 0
                };
            }
        }
    }
    if (all < MIN_CELLS){
        return -1;
    }

    size_t used = all;
    for (int rounds = fog ? 3 : 0; ; rounds--){
        struct Group{
            double n = 0;
            double a = 0;
            double b = 0;
        };
        Group groups[FOG_CELLS * FOG_CELLS];
        double aa = 0, bb = 0, ab = 0;
        for (size_t i = 0; i < used; i++){
            const Cell& cell = cells[i];
            Group& group = groups[cell.group];
            group.n += 1;
            group.a += cell.a;
            group.b += cell.b;
            aa += cell.a * cell.a;
            bb += cell.b * cell.b;
            ab += cell.a * cell.b;
        }
        for (const Group& group : groups){
            if (group.n > 0){
                aa -= group.a * group.a / group.n;
                bb -= group.b * group.b / group.n;
                ab -= group.a * group.b / group.n;
            }
        }
        //  (Hardly any difference in brightness: nothing to go by.)
        if (aa < (fog ? 1. : 4.) * (double)used || bb < 4. * (double)used){
            return -1;
        }
        if (rounds == 0){
            return ab / sqrt(aa * bb);
        }
        //  How far each cell is off the line through the ones of this round.
        for (size_t i = 0; i < all; i++){
            Cell& cell = cells[i];
            const Group& group = groups[cell.group];
            cell.off = group.n > 0
                ? std::abs(cell.a - group.a / group.n - ab / bb * (cell.b - group.b / group.n))
                : 1000;
        }
        used = all - all / 16;
        std::nth_element(
            cells, cells + used, cells + all,
            [](const Cell& left, const Cell& right){ return left.off < right.off; }
        );
    }
}

}


std::string Place::summary() const{
    if (!known){
        return "not enough of the map to tell";
    }
    char text[128];
    snprintf(
        text, sizeof(text), "(%d, %d) tiles from there, fit %.3f, the next best %.3f - %s",
        x, y, best, next, clear ? "clear" : "unclear"
    );
    return text;
}


Place find_place(
    const AutoStoryScroll::Screen& screen,
    const std::string& map, int x, int y, int reach
){
    return find_place(MAP_SET, screen, map, x, y, reach);
}


namespace{

//  The tiles to compare the screen with, counted from the expected one.
struct Tiles{
    int left;
    int top;
    int right;
    int bottom;
};

Place find_place_in(
    const MapSet& maps,
    const AutoStoryScroll::Screen& screen,
    const std::string& map, int x, int y, const Tiles& tiles, int rows = CELLS_Y, bool name = false
){
    Place place;
    const int index = find_map(maps, map);
    if (index < 0){
        return place;
    }

    double seen[CELLS_X * CELLS_Y];
    for (int cy = 0; cy < CELLS_Y; cy++){
        for (int cx = 0; cx < CELLS_X; cx++){
            int sum = 0;
            for (int py = 0; py < CELL_PIXELS; py++){
                for (int px = 0; px < CELL_PIXELS; px++){
                    sum += screen.at(cx * CELL_PIXELS + px, cy * CELL_PIXELS + py);
                }
            }
            seen[cy * CELLS_X + cx] = (double)sum / (CELL_PIXELS * CELL_PIXELS);
        }
    }

    const Window window(
        maps, index, x + tiles.left - LEFT_TILES, y + tiles.top - UP_TILES,
        tiles.right - tiles.left + 2 * LEFT_TILES + 1, tiles.bottom - tiles.top + 2 * UP_TILES + 1
    );
    for (int dy = tiles.top; dy <= tiles.bottom; dy++){
        for (int dx = tiles.left; dx <= tiles.right; dx++){
            //  Nobody stands outside of the maps: that part is not compared, so a
            //  place beyond the edge can fit better than the right one (the
            //  Lavaridge Gym of Ruby and Sapphire, three tiles beside it).
            if (window.tile(x + dx, y + dy) < 0){
                continue;
            }
            const double value = fit(seen, window, x + dx, y + dy, maps.maps[index].fog, rows, name);
            if (value > place.best){
                place.next = place.best;
                place.best = value;
                place.x = dx;
                place.y = dy;
            }else if (value > place.next){
                place.next = value;
            }
        }
    }
    place.known = place.best > -1;
    place.clear = place.best >= (maps.maps[index].fog ? MIN_FIT_IN_FOG : MIN_FIT) &&
        place.best - place.next >= MIN_GAP &&
        1 - place.next >= MIN_GAP_RATIO * (1 - place.best);
    return place;
}

}


Place find_place(
    const MapSet& maps,
    const AutoStoryScroll::Screen& screen,
    const std::string& map, int x, int y, int reach, int rows
){
    return find_place_in(maps, screen, map, x, y, Tiles{-reach, -reach, reach, reach}, std::min(rows, CELLS_Y));
}

Place find_place_on_run(
    const AutoStoryScroll::Screen& screen,
    const std::string& map, int x, int y,
    int dir_x, int dir_y, int back, int ahead, int reach
){
    //  (The expected tile itself is always one of them, also when the player
    //  has more to go than the whole run.)
    back = std::max(back, 0);
    ahead = std::max(ahead, 0);
    const Tiles tiles{
        std::min(-dir_x * back, dir_x * ahead) - reach, std::min(-dir_y * back, dir_y * ahead) - reach,
        std::max(-dir_x * back, dir_x * ahead) + reach, std::max(-dir_y * back, dir_y * ahead) + reach
    };
    const Place place = find_place_in(MAP_SET, screen, map, x, y, tiles);
    if (!name_is_up(screen)){
        return place;
    }
    //  The run went onto another map, and its name is up: the same without the
    //  cells under it. (From Route 13 onto Route 12 over the water,
    //  2 January 2027: a MAX REPEL wore off on the way, its text closed by
    //  itself as the d-pad was held, and the player stopped 5 tiles short. That
    //  place fitted best, but 0.695 was not clear; the next run went on from
    //  there, and ended in the failure.)
    //  On a third of the tiles of the maps that join on, drawn from the map data
    //  with a name over them: 92% clear this way, 39% before, and 47 wrong, not
    //  107, of 32,912.
    const Place without_name = find_place_in(MAP_SET, screen, map, x, y, tiles, CELLS_Y, true);
    return without_name.clear && (!place.clear || without_name.best > place.best) ? without_name : place;
}

namespace{
//  Every tile of every map of the game was compared with these places (23
//  December 2026): outside of the Pokemon Centers none is taken for one
//  of them. (A tile or more beside them is not told: the black around a
//  room makes a corner of Viridian Forest look like that.) Pictures of a
//  capture card fit 0.98 and better.
struct NurseSpot{
    Nurse nurse;
    const char* map;
    int x;
    int y;
};
const NurseSpot NURSE_SPOTS[] = {
    {Nurse::POKEMON_CENTER, "Viridian City Pokemon Center 1F", 7, 4},
    {Nurse::INDIGO_PLATEAU, "Indigo Plateau Pokemon Center 1F", 13, 12},
    {Nurse::ONE_ISLAND, "One Island Pokemon Center 1F", 5, 4},
};
}

double nurse_fit(const AutoStoryScroll::Screen& screen){
    double best = -1;
    for (const NurseSpot& spot : NURSE_SPOTS){
        best = std::max(best, find_place(screen, spot.map, spot.x, spot.y, 0).best);
    }
    //  She heals there as well, but a loss does not end in front of her.
    return std::max(best, find_place(screen, "Trainer Tower Lobby", 4, 11, 0).best);
}

Nurse nurse_after_loss(const AutoStoryScroll::Screen& screen, Place* place){
    for (const NurseSpot& spot : NURSE_SPOTS){
        const Place found = find_place(screen, spot.map, spot.x, spot.y);
        if (found.clear && found.x == 0 && found.y == 0 && found.best >= MIN_NURSE_FIT){
            if (place != nullptr){
                *place = found;
            }
            return spot.nurse;
        }
    }
    return Nurse::NONE;
}

const char* nurse_name(Nurse nurse){
    switch (nurse){
    case Nurse::INDIGO_PLATEAU: return "the Pokemon Center of the Indigo Plateau";
    case Nurse::ONE_ISLAND:     return "the Pokemon Center of One Island";
    case Nurse::POKEMON_CENTER: return "a Pokemon Center";
    case Nurse::NONE:           break;
    }
    return "no Pokemon Center";
}

bool view_from(int16_t (&cells)[CELLS_X * CELLS_Y], const std::string& map, int x, int y){
    return view_from(MAP_SET, cells, map, x, y);
}
bool view_from(
    const MapSet& maps,
    int16_t (&cells)[CELLS_X * CELLS_Y], const std::string& map, int x, int y
){
    const int index = find_map(maps, map);
    if (index < 0){
        return false;
    }
    const Window window(
        maps, index, x - LEFT_TILES, y - UP_TILES, 2 * LEFT_TILES + 1, 2 * UP_TILES + 1
    );
    for (int cy = 0; cy < CELLS_Y; cy++){
        for (int cx = 0; cx < CELLS_X; cx++){
            cells[cy * CELLS_X + cx] = (int16_t)window.cell(x, y, cx, cy);
        }
    }
    return true;
}


}
}
}
}
