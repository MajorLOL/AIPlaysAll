/*  AIPlaysAll AI Plays: Super Mario Land in an emulator
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <queue>
#include <set>
#include <tuple>
#include <utility>
#include "../ClaudePlays_AnyGame.h"
#include "ClaudePlays_ExactPad.h"
#include "ClaudePlays_MarioLand.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

namespace MarioLand{

namespace{

//  Tiles by their number in the game.
const uint8_t HIDDEN_BLOCK = 0x5f;
const uint8_t FIRST_SOLID = 0x60;
const uint8_t PIPE = 0x70;
const uint8_t ITEM_BLOCK = 0x80;
const uint8_t COIN_BLOCK = 0x81;
const uint8_t BRICK = 0x82;
const uint8_t SWITCH = 0xe1;
const uint8_t SPIKE = 0xed;
const uint8_t COIN = 0xf4;

//  How many pixels a jump goes up in each of its frames; it comes down by the
//  same numbers from the end. A jump while running begins at the first, any
//  other at the third.
const int HEIGHTS[] = {4, 4, 3, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 0, 1, 0, 1, 0, 0};
const int HEIGHT_COUNT = 26;
//  Letting go of A early goes on from here.
const int LET_GO_INDEX = 15;
const int STOMP_INDEX = 13;
//  Lower than this he has fallen out of the picture.
const int LOWEST_Y = 176;
//  Where the picture begins to follow Mario.
const int MIDDLE_X = 0x50;

//  What can be jumped through from below and stood on, in each world.
bool passes_from_below(int world, uint8_t tile){
    switch (world){
    case 1:
        return tile == 0x68 || tile == 0x69 || tile == 0x6a || tile == 0x7c;
    case 2:
        return tile == 0x60 || tile == 0x61 || tile == 0x63 || tile == 0x7c;
    default:
        return tile == 0x7c;
    }
}

int floor_eighth(int pixels){
    return pixels >= 0 ? pixels / 8 : -((7 - pixels) / 8);
}
//  The row of the screen that a height of the game's objects is in.
int row_of(int y){
    return floor_eighth(y - 16);
}

}


std::vector<Column> read_level(const std::vector<uint8_t>& bank, int level){
    const int BASE = 0x4000;
    const auto at = [&](int address) -> int{
        const int index = address - BASE;
        return index >= 0 && index < (int)bank.size() ? bank[(size_t)index] : -1;
    };
    const auto word = [&](int address){
        const int low = at(address);
        const int high = at(address + 1);
        return low < 0 || high < 0 ? -1 : low + high * 256;
    };
    std::vector<Column> ret;
    if (level < 0 || level > 12){
        return ret;
    }
    const int screens = word(BASE + level * 2);
    if (screens < BASE || screens >= 0x8000){
        return ret;
    }
    for (int screen = 0; screen < 64; screen++){
        const int first = at(screens + screen * 2);
        if (first == 0xff){
            return ret;
        }
        int at_byte = word(screens + screen * 2);
        if (at_byte < BASE || at_byte >= 0x8000){
            return {};
        }
        for (int column = 0; column < 20; column++){
            Column tiles;
            tiles.fill(BLANK);
            //  Runs of tiles, each with the row it begins in and its length,
            //  until a byte that ends the column.
            for (int run = 0;; run++){
                const int head = at(at_byte++);
                if (head < 0 || run > 16){
                    return {};
                }
                if (head == 0xfe){
                    break;
                }
                int row = head >> 4;
                int count = (head & 0x0f) == 0 ? 16 : (head & 0x0f);
                while (count > 0){
                    const int tile = at(at_byte++);
                    if (tile < 0){
                        return {};
                    }
                    if (tile == 0xfd){
                        //  The next one fills the rest of the run.
                        const int same = at(at_byte++);
                        if (same < 0){
                            return {};
                        }
                        for (; count > 0; count--, row++){
                            if (row < 16){
                                tiles[(size_t)row] = (uint8_t)same;
                            }
                        }
                        break;
                    }
                    if (row < 16){
                        tiles[(size_t)row] = (uint8_t)tile;
                    }
                    row++;
                    count--;
                }
            }
            ret.push_back(tiles);
        }
    }
    return {};
}


uint8_t Tiles::at(int column, int row) const{
    if (row < 2 || row > 17 || !knows(column)){
        return BLANK;
    }
    return columns[(size_t)(column - first)][(size_t)(row - 2)];
}
bool Tiles::holds(int column, int row) const{
    const uint8_t tile = at(column, row);
    return tile >= FIRST_SOLID && tile != COIN;
}
bool Tiles::solid(int column, int row) const{
    const uint8_t tile = at(column, row);
    return tile >= FIRST_SOLID && tile != COIN && !passes_from_below(world, tile);
}


void Moving::step(const Pad& pad){
    if (dead || won || lost || tiles == nullptr){
        return;
    }
    frames++;

    //  The enemies and the platforms.
    int carried_x = 0;
    int carried_y = 0;
    for (Foe& foe : foes){
        const bool carries = foe.platform && jump != 1 && ground &&
            y + 10 == foe.y - 8 * (foe.height - 1) && x >= foe.x - 2 && x < foe.x + 8 * foe.width + 3;
        if ((foe.flags & 2) != 0){
            const uint8_t below = tiles->at(floor_eighth(foe.x + 4), row_of(foe.y + 8));
            if (below < HIDDEN_BLOCK || below >= 0xf0){
                foe.y++;
                continue;
            }
        }
        if (foe.waited < foe.delay){
            foe.waited++;
            continue;
        }
        foe.waited = 0;
        if (foe.speed_x != 0){
            const int side = foe.right ? foe.x + 8 * foe.width : foe.x;
            const uint8_t wall = tiles->at(floor_eighth(side), row_of(foe.y));
            const bool stopped = wall >= HIDDEN_BLOCK && wall < 0xf0 && (foe.flags & 0x0c) != 0;
            const uint8_t next = tiles->at(floor_eighth(foe.right ? side - 3 : foe.x + 3), row_of(foe.y + 8));
            const bool edge = (foe.flags & 1) != 0 && (next < HIDDEN_BLOCK || next >= 0xf0);
            if (stopped || edge){
                foe.right = !foe.right;
            }else{
                const int moved = foe.right ? foe.speed_x : -foe.speed_x;
                foe.x += moved;
                carried_x += carries ? moved : 0;
            }
        }
        if (foe.speed_y != 0){
            const int moved = foe.down ? foe.speed_y : -foe.speed_y;
            foe.y += moved;
            carried_y += carries ? moved : 0;
        }
    }
    x += carried_x;
    screen_x += carried_x;
    y += carried_y;

    //  The buttons.
    const bool pressed_a = pad.a && !a_before;
    a_before = pad.a;
    if (pad.b){
        if (jump == 0){
            pace = momentum < 3 ? 2 : 4;
        }
    }else if (pace == 4){
        pace = 2;
    }
    if (pad.a){
        if (jump == 0 && ground && pressed_a){
            ground = false;
            if (pace != 4){
                pace = 2;
                height_index = 2;
            }
            momentum = 0x30;
            jump = 1;
        }
    }else if (jump == 1 && height_index < LET_GO_INDEX){
        height_index = LET_GO_INDEX;
    }

    //  Up and down in a jump.
    if (jump == 1){
        if (height_index >= HEIGHT_COUNT){
            jump = 2;
            y += HEIGHTS[HEIGHT_COUNT - 1];
            height_index = HEIGHT_COUNT - 2;
        }else{
            y -= HEIGHTS[height_index++];
        }
    }else if (jump == 2){
        if (height_index < 0){
            jump = 0;
            height_index = 0;
        }else{
            y += HEIGHTS[std::min(height_index, HEIGHT_COUNT - 1)];
            height_index--;
        }
    }

    //  His head against a block.
    if (jump == 1){
        for (const int side : {2, -2}){
            const int column = floor_eighth(x + side);
            const uint8_t tile = tiles->at(column, row_of(y - 3));
            if (tile == COIN){
                coins++;
                break;
            }
            if (tile >= HIDDEN_BLOCK && !passes_from_below(tiles->world, tile)){
                if (tile != HIDDEN_BLOCK){
                    jump = 2;
                    height_index = std::min(height_index, HEIGHT_COUNT - 1);
                }
                break;
            }
        }
    }

    //  His feet.
    const auto land = [&](int height){
        y = height;
        jump = 0;
        height_index = 0;
        ground = true;
        momentum = std::min(momentum, 6);
    };
    if (jump != 1){
        const int row = row_of(y + 11);
        const int left_foot = floor_eighth(x - 2);
        const int right_foot = floor_eighth(x - 2 + (pace == 4 && jump == 0 ? 8 : 4));
        const int column = tiles->holds(left_foot, row) ? left_foot : right_foot;
        if (tiles->holds(column, row)){
            const uint8_t tile = tiles->at(column, row);
            land(((y - 2) & ~3) | 6);
            if (tile == SPIKE && !safe){
                hurt = true;
                dead = !tall;
            }
            if (tile == SWITCH){
                won = true;
            }
        }else if (jump == 0){
            y += 3;
            ground = false;
            pace = pace == 0 ? 2 : pace;
        }
        if (y >= LOWEST_Y){
            dead = true;
            return;
        }
        //  Platforms.
        for (const Foe& foe : foes){
            const int top = foe.y - 8 * (foe.height - 1);
            const int above = top - (y + 6);
            if (foe.platform && above >= 0 && above < 7 && x > foe.x - 3 && x < foe.x + 8 * foe.width + 3){
                land(top - 10);
                break;
            }
        }
    }

    //  To the sides.
    const auto go = [&](bool to_right, bool held){
        const int side = to_right ? 6 : -6;
        for (const int height : {7, 3}){
            if (height == 3 && !tall){
                break;
            }
            const int column = floor_eighth(x + side);
            const int row = row_of(y + height);
            if (tiles->at(column, row) == SWITCH){
                won = true;
            }
            if (tiles->solid(column, row)){
                pace = 2;
                return;
            }
        }
        if (held && momentum != 6){
            momentum++;
            direction = to_right ? 0x10 : 0x20;
        }
        half ^= 1;
        const int index = pace + half;
        const int moved = index == 0 ? 0 : index == 5 ? 2 : 1;
        if (to_right){
            x += moved;
            if (!follows || screen_x <= MIDDLE_X){
                screen_x += moved;
            }
        }else if (screen_x >= 0x0f){
            x -= moved;
            screen_x -= moved;
        }
    };
    if (direction == 1){
        if (momentum == 0){
            direction = 0;
        }else{
            momentum--;
        }
    }else{
        if (momentum == 6 && pace == 0){
            pace = 2;
        }
        if (pad.down && tall && jump == 0 && ((!pad.left && !pad.right) || momentum == 0)){
            momentum = 0;
        }else if (pad.right || pad.left){
            const bool to_right = pad.right;
            if (direction == (to_right ? 0x20 : 0x10)){
                direction = 1;
                momentum = 8;
            }else{
                go(to_right, true);
            }
        }else if (momentum > 0){
            pace = 0;
            momentum--;
            if (direction == 0x10 || direction == 0x20){
                go(direction == 0x10, false);
            }
        }else{
            direction = 0;
            if (jump == 0){
                pace = 0;
            }
        }
    }

    //  What he touches.
    for (Foe& foe : foes){
        if (foe.platform || foe.width == 0 || foe.height == 0 || (!foe.harm && !foe.stomp)){
            continue;
        }
        const int right = foe.x + 8 * foe.width;
        const bool touches =
            y - (tall ? 2 : 0) < foe.y + 8 && y + 6 >= foe.y - 8 * (foe.height - 1) &&
            x + 2 >= foe.x && x - 3 < right;
        if (!touches){
            //  In which order the game does all of this within a frame is not
            //  known: it can be a frame ahead or behind.
            close = close || (foe.harm && !safe && y >= foe.y - 6 &&
                y - (tall ? 2 : 0) < foe.y + 11 && y + 9 >= foe.y - 8 * (foe.height - 1) &&
                x + 6 >= foe.x && x - 7 < right);
            continue;
        }
        if (safe){
            foe.harm = foe.stomp = false;
        }else if (y < foe.y - 3){
            if (foe.stomp){
                stomped++;
                foe.harm = foe.stomp = false;
                ground = false;
                jump = 1;
                height_index = STOMP_INDEX;
            }
        }else if (foe.harm){
            hurt = true;
            dead = dead || !tall;
        }
    }
    //  The picture stops at the level's last column, and he walks out of it.
    if (!tiles->columns.empty() && x >= tiles->end() * 8 - 8){
        won = tiles->whole;
        lost = !tiles->whole;
    }
}

}


using namespace MarioLand;

namespace{

//  What the program knows of the kinds of enemies, by the game's number.
enum class Manner{
    ENEMY,          //  Hurts; a jump on it beats it.
    DANGER,         //  Hurts, and cannot be jumped on.
    PLATFORM,       //  Something to stand on.
    ITEM,           //  Good to have.
    NOTHING,        //  Beaten, smoke, points.
};
struct Kind{
    uint8_t id;
    Manner manner;
    const char* name;
};
const Kind KINDS[] = {
    {0x00, Manner::ENEMY, "Chibibo (walks, a jump beats it)"},
    {0x01, Manner::NOTHING, "beaten Chibibo"},
    {0x02, Manner::DANGER, "Pakkun Flower (a plant in a pipe, stays down while Mario is next to it)"},
    {0x03, Manner::NOTHING, "place where boulders fall"},
    {0x04, Manner::ENEMY, "Nokobon (a turtle; after a jump on it, its shell explodes: get away)"},
    {0x05, Manner::DANGER, "Nokobon's bomb (explodes soon: keep 3 tiles away)"},
    {0x06, Manner::DANGER, "Genkotsu (a fist that drops)"},
    {0x07, Manner::PLATFORM, "lift"},
    {0x08, Manner::DANGER, "King Totomesu (the boss, spits fire; jump over him to the switch behind)"},
    {0x09, Manner::DANGER, "Pompon Flower (walks, throws spores)"},
    {0x0a, Manner::PLATFORM, "platform that goes left and right"},
    {0x0b, Manner::PLATFORM, "platform that goes up and down"},
    {0x0c, Manner::PLATFORM, "slab that falls once stood on"},
    {0x0d, Manner::NOTHING, "beaten enemy"},
    {0x0e, Manner::ENEMY, "Kumo or Fly (hops toward Mario, a jump beats it)"},
    {0x0f, Manner::NOTHING, "beaten Fly"},
    {0x10, Manner::DANGER, "Honen (a fish skeleton that leaps up from below)"},
    {0x11, Manner::NOTHING, "beaten enemy"},
    {0x12, Manner::NOTHING, "beaten enemy"},
    {0x13, Manner::PLATFORM, "lift"},
    {0x14, Manner::PLATFORM, "lift going up"},
    {0x15, Manner::NOTHING, "beaten enemy"},
    {0x16, Manner::ENEMY, "Mekabon (a robot that throws its head)"},
    {0x17, Manner::DANGER, "Mekabon's flying head"},
    {0x18, Manner::ENEMY, "Mekabon without its head"},
    {0x19, Manner::NOTHING, "beaten enemy"},
    {0x1a, Manner::DANGER, "Dragonzamasu (the boss: shoot it)"},
    {0x1c, Manner::NOTHING, "beaten enemy"},
    {0x1d, Manner::DANGER, "Yurarin (a sea horse)"},
    {0x1e, Manner::DANGER, "breath of fire"},
    {0x20, Manner::DANGER, "Gunion (an octopus that splits)"},
    {0x21, Manner::NOTHING, "explosion"},
    {0x22, Manner::DANGER, "Gunion's fireball"},
    {0x23, Manner::DANGER, "fireball"},
    {0x24, Manner::DANGER, "Yurarin Boo (a sea horse that spits fire)"},
    {0x25, Manner::ENEMY, "Suu (a spider that drops down)"},
    {0x27, Manner::NOTHING, "explosion"},
    {0x28, Manner::ITEM, "mushroom coming out"},
    {0x29, Manner::ITEM, "mushroom (makes Mario big)"},
    {0x2a, Manner::ITEM, "heart coming out"},
    {0x2b, Manner::ITEM, "heart (one more life)"},
    {0x2d, Manner::ITEM, "flower coming out"},
    {0x2e, Manner::ITEM, "flower (Mario can throw a superball with B)"},
    {0x30, Manner::DANGER, "Torion (a school of fish)"},
    {0x31, Manner::ENEMY, "Tokotoko (a stone head that runs)"},
    {0x32, Manner::DANGER, "Hiyoihoi (the boss, throws boulders; superballs beat him, or get to the switch behind him)"},
    {0x34, Manner::ITEM, "star (Mario cannot be hurt for a while)"},
    {0x35, Manner::DANGER, "falling spike"},
    {0x36, Manner::PLATFORM, "block that falls once stood on"},
    {0x37, Manner::PLATFORM, "falling block"},
    {0x38, Manner::PLATFORM, "platform that goes slantwise"},
    {0x39, Manner::PLATFORM, "platform that goes slantwise"},
    {0x3a, Manner::PLATFORM, "small platform that goes up and down"},
    {0x3b, Manner::PLATFORM, "small platform that goes left and right"},
    {0x3c, Manner::ENEMY, "Batadon (a stone head with wings)"},
    {0x3d, Manner::NOTHING, "beaten Batadon"},
    {0x3f, Manner::ENEMY, "Gao (a sphinx that spits fire)"},
    {0x40, Manner::NOTHING, "beaten enemy"},
    {0x42, Manner::ENEMY, "Bunbun (a fly that drops spears)"},
    {0x43, Manner::NOTHING, "beaten Bunbun"},
    {0x45, Manner::DANGER, "falling spear"},
    {0x47, Manner::PLATFORM, "Ganchan (a boulder; Mario can ride on top of it)"},
    {0x48, Manner::DANGER, "Tamao (a ball that cannot be beaten)"},
    {0x49, Manner::NOTHING, "cannon in a pipe"},
    {0x4b, Manner::DANGER, "Gira (a bullet)"},
    {0x51, Manner::DANGER, "spore"},
    {0x52, Manner::DANGER, "Roketon (a plane that shoots)"},
    {0x53, Manner::DANGER, "Chicken (flies at Mario)"},
    {0x54, Manner::DANGER, "Rotodisc (circles, cannot be beaten)"},
    {0x55, Manner::DANGER, "Pakkun Flower that hangs from a pipe"},
    {0x56, Manner::ENEMY, "Pionpi (hops; a jump only stuns it, it gets up again)"},
    {0x57, Manner::NOTHING, "stunned Pionpi"},
    {0x59, Manner::DANGER, "Chikako (a sparkling thing)"},
    {0x5a, Manner::DANGER, "Gira (a bullet) flying slantwise"},
    {0x5c, Manner::DANGER, "big cannonball"},
    {0x5d, Manner::DANGER, "cannonball"},
    {0x5e, Manner::DANGER, "cannonball"},
    {0x5f, Manner::DANGER, "cannonball"},
    {0x60, Manner::DANGER, "Tatanga (the last boss: shoot him)"},
    {0x61, Manner::DANGER, "Biokinton (the boss in the cloud: shoot it)"},
};
const Kind* kind_of(int id){
    for (const Kind& kind : KINDS){
        if (kind.id == id){
            return &kind;
        }
    }
    return nullptr;
}


struct LevelNote{
    const char* place;
    const char* note;
};
const LevelNote LEVEL_NOTES[12] = {
    {"Birabuto", "The first level: pyramids, pipes, a few gaps; the end has moving platforms."},
    {"Birabuto", "Over gaps and treetops (they can be jumped through from below); Bunbun drop spears."},
    {"Birabuto", "In the pyramid, with drops and lifts. At the end King Totomesu: jump over him when he is low and touch the switch behind him."},
    {"Muda", "Beside the water: Honen leap out of it, so cross right after one has gone down."},
    {"Muda", "More gaps and Honen, with lifts and falling blocks."},
    {"Muda", "The submarine: the picture moves on by itself, all four directions steer, A or B shoots. A wall that catches the submarine at the left edge costs a life. The boss is Dragonzamasu."},
    {"Easton", "Stone heads: Tokotoko run, Batadon fly; Ganchan (boulders) can be ridden."},
    {"Easton", "A cave with spikes and spiders."},
    {"Easton", "Falling blocks and lifts over gaps. At the end Hiyoihoi throws boulders: get past him to the switch."},
    {"Chai", "Bamboo and pipes; Pionpi get up again after a jump on them."},
    {"Chai", "More of it, with pipes that shoot and flying enemies."},
    {"Chai", "The plane: the picture moves on by itself, all four directions steer, A or B shoots. First Biokinton in a cloud, then Tatanga."},
};

//  What the game does, by its number for it. Null: it plays.
const char* state_words(int state){
    switch (state){
    case 0x00:
    case 0x0d:
        return nullptr;
    case 0x01: case 0x02: case 0x03: case 0x04:
        return "Mario has lost a life; the level starts again from the last checkpoint by itself (wait)";
    case 0x05: case 0x06: case 0x07: case 0x08:
        return "the level is done, the points are counted; the next one starts by itself (wait)";
    case 0x09: case 0x0a: case 0x0b: case 0x0c:
        return "Mario goes through a pipe (wait)";
    case 0x0e: case 0x0f:
        return "the title screen: START begins a new game (SELECT chooses \"continue\" if it is there)";
    case 0x10: case 0x11:
        return "a level starts (wait)";
    case 0x12: case 0x13: case 0x14: case 0x15: case 0x16: case 0x17: case 0x18: case 0x19: case 0x1a: case 0x1b:
        return "the bonus game: a ladder jumps between the floors, A stops it (Mario walks to the prize on the right by himself)";
    case 0x39: case 0x3a:
        return "game over: the title screen comes by itself, there \"continue\" can be chosen with SELECT if there is one";
    case 0x3b: case 0x3c:
        return "the time is up: Mario has lost a life (wait)";
    default:
        return state <= 0x3d ? "a scene of the story plays by itself (wait)" : "something the program does not know";
    }
}


//  Everything that is read at once.
struct Seen{
    int state = 0;
    int world = 1;
    int level = 1;
    int index = 0;
    bool paused = false;
    bool demo = false;
    bool underground = false;
    int power = 0;
    bool superball = false;
    int star = 0;
    int lives = 0;
    int coins = 0;
    int time = 0;
    //  The level's first column is where Mario starts: the game's 60.
    int column = 0;
    Moving mario;
    //  The drawn columns, by the game's own numbers.
    Tiles tiles;
    //  What is in the blocks and pipes of the drawn columns (0: nothing).
    std::vector<Column> inside;
    std::vector<Foe> items;
    bool end_in_sight = false;
    //  The game is not a scene, and its numbers make sense.
    bool plays() const{ return !demo && (state == 0x00 || state == 0x0d); }
    bool shooter() const{ return state == 0x0d; }

    uint8_t inside_at(int column_at, int row) const{
        const int at = column_at - tiles.first;
        if (at < 0 || at >= (int)inside.size() || row < 2 || row > 17){
            return 0;
        }
        return inside[(size_t)at][(size_t)(row - 2)];
    }
};
const int START_COLUMN = 60;


//  Buttons for a number of frames, as the simulation takes them.
struct Move{
    Pad pad;
    int frames = 0;
};
std::vector<std::string> buttons_of(const Pad& pad){
    std::vector<std::string> ret;
    if (pad.right){
        ret.push_back("RIGHT");
    }
    if (pad.left){
        ret.push_back("LEFT");
    }
    if (pad.down){
        ret.push_back("DOWN");
    }
    if (pad.a){
        ret.push_back("A");
    }
    if (pad.b){
        ret.push_back("B");
    }
    return ret;
}
std::vector<PadStep> steps_of(const std::vector<Move>& moves){
    std::vector<PadStep> ret;
    for (const Move& move : moves){
        ret.push_back(PadStep{buttons_of(move.pad), move.frames});
    }
    return ret;
}

//  A try in the program: the moves, and after them the last direction until he
//  stands.
struct Tried{
    Moving after;
    std::vector<Move> moves;
    //  The highest he got, in pixels above the start.
    int highest = 0;
};
const int LONGEST_FLIGHT = 140;

Tried try_moves(Moving start, std::vector<Move> moves, bool until_he_stands){
    Tried ret;
    const int first_y = start.y;
    const auto one = [&](const Pad& pad){
        start.step(pad);
        ret.highest = std::max(ret.highest, first_y - start.y);
        return !start.dead && !start.won && !start.lost;
    };
    bool goes_on = true;
    size_t used = 0;
    for (; used < moves.size() && goes_on; used++){
        for (int frame = 0; frame < moves[used].frames; frame++){
            if (!one(moves[used].pad)){
                moves[used].frames = frame + 1;
                goes_on = false;
                break;
            }
        }
    }
    moves.resize(used);
    if (goes_on && until_he_stands){
        Pad pad = moves.empty() ? Pad() : moves.back().pad;
        pad.a = false;
        int frames = 0;
        while (goes_on && !start.stands() && frames < LONGEST_FLIGHT){
            goes_on = one(pad);
            frames++;
        }
        if (frames > 0){
            moves.push_back(Move{pad, frames});
        }
    }
    ret.after = std::move(start);
    ret.moves = std::move(moves);
    return ret;
}


//  A way over the next tiles, found by trying: the cheapest in frames that
//  hurts nobody and ends on the ground.
struct Way{
    bool found = false;
    std::vector<std::vector<Move>> parts;
    Moving end;
    int tried = 0;
};
const std::vector<std::vector<Move>>& choices_on_ground(){
    static const std::vector<std::vector<Move>> CHOICES = []{
        const auto pad = [](bool right, bool left, bool a, bool b){
            Pad ret;
            ret.right = right;
            ret.left = left;
            ret.a = a;
            ret.b = b;
            return ret;
        };
        std::vector<std::vector<Move>> ret;
        const Pad run = pad(true, false, false, true);
        const Pad walk = pad(true, false, false, false);
        const Pad none;
        ret.push_back({Move{run, 8}});
        for (const int hold : {27, 18, 11, 5, 1}){
            ret.push_back({Move{pad(true, false, true, true), hold}, Move{run, 1}});
        }
        ret.push_back({Move{walk, 6}});
        for (const int hold : {27, 14, 6, 1}){
            ret.push_back({Move{pad(true, false, true, false), hold}, Move{walk, 1}});
        }
        //  Over there and then straight down.
        ret.push_back({Move{pad(true, false, true, true), 27}, Move{none, 1}});
        ret.push_back({Move{pad(true, false, true, false), 20}, Move{none, 1}});
        ret.push_back({Move{none, 10}});
        ret.push_back({Move{none, 40}});
        ret.push_back({Move{pad(false, true, false, true), 14}});
        ret.push_back({Move{pad(false, true, true, true), 27}, Move{pad(false, true, false, true), 1}});
        ret.push_back({Move{pad(false, false, true, false), 27}, Move{walk, 1}});
        return ret;
    }();
    return CHOICES;
}

//  Standing with a foot over the edge is close to a fall: the program's frames
//  can be one off from the game's.
int edge_cost(const Moving& mario){
    for (const Foe& foe : mario.foes){
        if (foe.platform && mario.y + 10 == foe.y - 8 * (foe.height - 1) &&
            mario.x > foe.x - 3 && mario.x < foe.x + 8 * foe.width + 3
        ){
            const int inside = std::min(mario.x - foe.x, foe.x + 8 * foe.width - mario.x);
            return inside >= 4 ? 0 : 60;
        }
    }
    const int row = row_of(mario.y + 11);
    const bool left = mario.tiles->holds(floor_eighth(mario.x - 4), row);
    const bool right = mario.tiles->holds(floor_eighth(mario.x + 4), row);
    return left && right ? 0 : 60;
}
//  He only hangs on the side of a wall with the tip of a foot: the next step is
//  a fall.
bool hangs_on_a_wall(const Moving& mario){
    const int left = floor_eighth(mario.x - 2);
    const int right = floor_eighth(mario.x + 6);
    for (int row = row_of(mario.y + 11) - 1; row <= row_of(mario.y + 11); row++){
        if (mario.tiles->holds(left, row)){
            return false;
        }
        if (mario.tiles->holds(right, row) && mario.tiles->solid(right, row - 1)){
            return true;
        }
    }
    return false;
}
//  How close an enemy is where he ends up.
int foe_cost(const Moving& mario){
    int ret = 0;
    for (const Foe& foe : mario.foes){
        if (foe.platform || !foe.harm){
            continue;
        }
        const int away = foe.x > mario.x ? foe.x - mario.x : mario.x - (foe.x + 8 * foe.width);
        if (away < 14 && std::abs(foe.y - mario.y) < 20){
            ret += 14 - std::max(0, away);
        }
    }
    return ret;
}

//  In the air: how to hold the pad for the next frames so that he comes down
//  well. "planned" is what the jump was meant with.
Pad pad_in_the_air(const Moving& start, const Pad& planned, int& frames){
    std::vector<Pad> pads = {planned};
    for (const int option : {0, 1, 2, 3, 4}){
        Pad held;
        held.right = option < 2;
        held.left = option > 2;
        held.b = option == 0 || option == 4;
        pads.push_back(held);
    }
    double best = 1e9;
    Pad chosen = planned;
    frames = 6;
    for (size_t first = 0; first < pads.size(); first++){
        for (size_t then = 0; then < pads.size(); then++){
            for (const int until : {4, 8, 14, 22}){
                if (first == then && until != 8){
                    continue;
                }
                const Tried tried = try_moves(start, {Move{pads[first], until}, Move{pads[then], 1}}, true);
                const Moving& end = tried.after;
                double cost = first == 0 ? 0 : 6;
                cost += then == first ? 0 : 4;
                cost -= (end.x - start.x) / 2.0;
                if (end.dead || end.lost){
                    cost += 10000;
                }else if (end.hurt){
                    cost += 5000;
                }else if (!end.won){
                    cost += (hangs_on_a_wall(end) ? 5000 : 0) + (end.close ? 80 : 0) + 2 * edge_cost(end) + foe_cost(end);
                }
                if (cost < best){
                    best = cost;
                    chosen = pads[first];
                    frames = std::min(6, until);
                }
            }
        }
    }
    //  Not into the ground and on: he may stand before that.
    const Tried straight = try_moves(start, {Move{chosen, 1}}, true);
    frames = std::clamp(std::min(frames, straight.after.frames - start.frames), 1, 6);
    return chosen;
}

Way find_way_right(const Moving& start, int goal_x, int most_tried){
    struct Node{
        Moving mario;
        int parent = -1;
        int choice = -1;
        int cost = 0;
    };
    Way ret;
    std::vector<Node> nodes;
    std::vector<std::vector<Move>> played;
    //  The cost with what is left at a run, and the node.
    using Entry = std::pair<double, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
    std::set<std::tuple<int, int, int, int, int>> been;

    const auto rest = [&](const Moving& mario){
        return (double)std::max(0, goal_x - mario.x) / 1.5;
    };
    Node first;
    first.mario = start;
    first.mario.a_before = false;
    nodes.push_back(first);
    played.push_back({});
    open.push({rest(start), 0});
    int best = 0;
    while (!open.empty() && ret.tried < most_tried){
        const int at = open.top().second;
        open.pop();
        const Moving from = nodes[(size_t)at].mario;
        if (from.x >= goal_x || from.won){
            best = at;
            ret.found = true;
            break;
        }
        const std::vector<std::vector<Move>>& choices = choices_on_ground();
        for (size_t choice = 0; choice < choices.size(); choice++){
            Moving mario = from;
            mario.a_before = false;
            Tried tried = try_moves(std::move(mario), choices[choice], true);
            ret.tried++;
            if (tried.after.dead || tried.after.hurt || tried.after.lost || (!tried.after.stands() && !tried.after.won)){
                continue;
            }
            if (!tried.after.won && hangs_on_a_wall(tried.after)){
                continue;
            }
            const auto key = std::make_tuple(
                tried.after.x / 4, tried.after.y / 4, tried.after.frames / 12, tried.after.momentum / 3, tried.after.stomped
            );
            if (!been.insert(key).second){
                continue;
            }
            Node node;
            node.parent = at;
            node.choice = (int)choice;
            node.cost = nodes[(size_t)at].cost + tried.after.frames - from.frames +
                edge_cost(tried.after) + foe_cost(tried.after) + (tried.after.close && !from.close ? 40 : 0);
            node.mario = std::move(tried.after);
            const double all = (double)node.cost + rest(node.mario);
            nodes.push_back(std::move(node));
            played.push_back(std::move(tried.moves));
            open.push({all, (int)nodes.size() - 1});
            if (nodes.back().mario.x > nodes[(size_t)best].mario.x){
                best = (int)nodes.size() - 1;
            }
        }
    }
    ret.end = nodes[(size_t)best].mario;
    for (int at = best; at > 0; at = nodes[(size_t)at].parent){
        ret.parts.insert(ret.parts.begin(), played[(size_t)at]);
    }
    return ret;
}



class MarioLandExpert : public GameExpert{
public:
    explicit MarioLandExpert(GameBus& bus)
        : m_bus(bus)
    {}

    virtual std::string name() const override{
        return "Super Mario Land (from its memory)";
    }
    virtual std::string instructions() const override;
    virtual std::vector<PlayTool> tools() const override;
    virtual std::string sees() override;
    virtual std::string advice() override;
    virtual PlayResult run(const PlayCall& call, PlayConsole& console) override;
    virtual void player_played() override{}

private:
    GameBus& m_bus;

    //  The whole level from the cartridge, once for each.
    int m_level_read = -1;
    std::vector<Column> m_level;
    //  The game's own table of what a jump on an enemy, a touch, ... does.
    bool m_table_searched = false;
    std::vector<uint8_t> m_table;

    Seen look();
    //  The drawn columns with those that follow in the cartridge behind them.
    Tiles far_tiles(const Seen& seen);
    void read_table();
    bool beaten_by_a_jump(int kind);
    bool touch_hurts(int kind);

    std::string status(const Seen& seen) const;
    std::string ahead(const Seen& seen, const Tiles& tiles) const;
    std::string foes(const Seen& seen) const;
    std::string blocks(const Seen& seen) const;
    std::string what_happened(const Seen& before, const Seen& after) const;

    PlayResult level_map(const PlayCall& call);
    PlayResult jumps();
    PlayResult moves(const PlayCall& call, PlayConsole& console);
    PlayResult go_right(const PlayCall& call, PlayConsole& console);
    PlayResult fly(const PlayCall& call, PlayConsole& console);
};


std::string MarioLandExpert::instructions() const{
    return
        "The program reads this game's memory: after each action it says where Mario is, what the ground ahead is like and "
        "which enemies are near. Lengths are in tiles (a tile is 8 pixels: a block is one tile, Mario is about 1.5 tiles wide "
        "and 2 high) and in frames (60 a second). \"Ahead\" is to the right. The picture only moves on to the right: there is "
        "no way back.\n"
        "Goal: through 12 levels, 1-1 to 4-3, each to its right end (the lower door ends the level, the upper one gives a "
        "bonus game first). Falling into a gap or the time running out costs a life; an enemy's touch makes a big Mario small "
        "and costs a small one a life. Any touch of an enemy from a little above counts as a jump on it.\n"
        "How Mario moves: walking 1 pixel a frame, running (B held) 1.5. A jump goes up as long as A is held: up to 4 tiles "
        "high and 6 far walking, 5 high and 9 far running. In the air, letting go of the direction or of B makes him slower "
        "for the rest of the jump, so keep them held until he lands.\n"
        "Tools: go_right looks for a safe way over the next tiles with the game's own rules and takes it: the quickest way on, "
        "in steps of 10 to 30 tiles. When it stops, or for a block, a pipe or a boss, use jumps (where each jump from here "
        "lands) and moves (buttons for exact frames; with only_try the program says what would come of it without doing it). "
        "level_map shows the tiles. In levels 2-3 and 4-3 Mario is in a submarine and a plane: use fly.";
}

std::vector<PlayTool> MarioLandExpert::tools() const{
    const std::string nothing = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}";
    std::vector<PlayTool> ret;
    ret.push_back(PlayTool{
        "go_right",
        "Super Mario Land: the program finds a way to the right over the next tiles (runs, jumps over gaps, walls and enemies) "
        "by trying it out with the game's own rules, and plays it. It looks again after every landing and stops when it is "
        "there, when it finds no safe way, or when something happens. Not in the levels with the submarine and the plane.",
        "{\"type\":\"object\",\"properties\":{\"tiles\":{\"type\":\"integer\",\"description\":\"How far, 2 to 60. Default 20.\"}},"
        "\"additionalProperties\":false}",
        false
    });
    ret.push_back(PlayTool{
        "moves",
        "Super Mario Land: holds buttons for exact numbers of frames, one step right after the other, for example "
        "[{\"buttons\":[\"RIGHT\",\"B\"],\"frames\":20},{\"buttons\":[\"RIGHT\",\"B\",\"A\"],\"frames\":27}]: a run, then a full jump. After the "
        "last step the direction (and B) stays held until Mario stands, unless until_he_stands is false. With only_try nothing "
        "is pressed: the result says where it would end.",
        "{\"type\":\"object\",\"properties\":{\"steps\":{\"type\":\"array\",\"items\":{\"type\":\"object\",\"properties\":{"
        "\"buttons\":{\"type\":\"array\",\"items\":{\"type\":\"string\",\"enum\":[\"A\",\"B\",\"UP\",\"DOWN\",\"LEFT\",\"RIGHT\"]},"
        "\"description\":\"Held together; empty: nothing.\"},"
        "\"frames\":{\"type\":\"integer\",\"description\":\"60 are a second. A jump is held 1 (low) to 27 (full).\"}},"
        "\"required\":[\"buttons\",\"frames\"]}},"
        "\"until_he_stands\":{\"type\":\"boolean\"},\"only_try\":{\"type\":\"boolean\"}},"
        "\"required\":[\"steps\"],\"additionalProperties\":false}",
        false
    });
    ret.push_back(PlayTool{
        "jumps",
        "Super Mario Land: where each kind of jump from here ends (walking or running, low to full, right or left): on the "
        "ground, on an enemy, in a gap. Nothing is pressed.",
        nothing, true
    });
    ret.push_back(PlayTool{
        "level_map",
        "Super Mario Land: the tiles from a little behind Mario to some tiles ahead, as letters, with the enemies in it.",
        "{\"type\":\"object\",\"properties\":{\"tiles_ahead\":{\"type\":\"integer\",\"description\":\"8 to 60. Default 24.\"}},"
        "\"additionalProperties\":false}",
        true
    });
    ret.push_back(PlayTool{
        "fly",
        "Super Mario Land, levels 2-3 and 4-3: steers the submarine or the plane by itself for some seconds: shoots all the "
        "time, keeps out of the way of enemies and walls and lines up with enemies to hit them.",
        "{\"type\":\"object\",\"properties\":{\"seconds\":{\"type\":\"integer\",\"description\":\"1 to 40. Default 15.\"}},"
        "\"additionalProperties\":false}",
        false
    });
    return ret;
}


void MarioLandExpert::read_table(){
    if (m_table_searched){
        return;
    }
    m_table_searched = true;
    //  Five bytes for each kind: what it becomes by a jump on it, a hit from
    //  below, a touch, a superball, the star. Its place differs from edition to
    //  edition, so it is looked for by what beaten enemies become.
    const std::vector<uint8_t> all = m_bus.read(0x0000, 0x4000);
    const size_t KIND_COUNT = 0x63;
    const std::pair<size_t, uint8_t> KNOWN[] = {{0x00, 0x01}, {0x04, 0x05}, {0x0e, 0x0f}, {0x3c, 0x3d}, {0x3f, 0x40}, {0x42, 0x43}, {0x56, 0x57}};
    for (size_t at = 0; at + KIND_COUNT * 5 <= all.size(); at++){
        bool good = true;
        for (const auto& known : KNOWN){
            good = good && all[at + known.first * 5] == known.second;
        }
        if (good){
            m_table.assign(all.begin() + (std::ptrdiff_t)at, all.begin() + (std::ptrdiff_t)(at + KIND_COUNT * 5));
            return;
        }
    }
}
bool MarioLandExpert::beaten_by_a_jump(int kind){
    const Kind* known = kind_of(kind);
    if (known != nullptr && (known->manner == Manner::NOTHING || known->manner == Manner::ITEM)){
        return false;
    }
    const size_t at = (size_t)kind * 5;
    if (at < m_table.size()){
        return m_table[at] != 0;
    }
    return known != nullptr && known->manner == Manner::ENEMY;
}
bool MarioLandExpert::touch_hurts(int kind){
    const Kind* known = kind_of(kind);
    if (known != nullptr && (known->manner == Manner::NOTHING || known->manner == Manner::ITEM)){
        return false;
    }
    const size_t at = (size_t)kind * 5 + 2;
    if (at < m_table.size()){
        return m_table[at] == 0xff;
    }
    return known == nullptr || known->manner != Manner::PLATFORM;
}


Seen MarioLandExpert::look(){
    read_table();
    Seen seen;
    const std::vector<uint8_t> high = m_bus.read(0xff80, 0x7f);
    const std::vector<uint8_t> mario = m_bus.read(0xc200, 0x10);
    const std::vector<uint8_t> objects = m_bus.read(0xd100, 0xa0);
    const std::vector<uint8_t> numbers = m_bus.read(0xda00, 0x20);
    const auto h = [&](int address){ return (int)high[(size_t)(address - 0xff80)]; };

    seen.state = h(0xffb3);
    seen.world = h(0xffb4) >> 4;
    seen.level = h(0xffb4) & 0x0f;
    seen.index = h(0xffe4);
    seen.paused = (h(0xffb2) & 1) != 0;
    seen.demo = h(0xff9f) != 0;
    seen.underground = h(0xfff9) != 0;
    seen.power = h(0xff99);
    seen.superball = h(0xffb5) != 0;
    seen.star = m_bus.read8(0xc0d3);
    seen.lives = from_bcd(numbers[0x15]);
    seen.coins = from_bcd((uint8_t)h(0xfffa));
    seen.time = from_bcd(numbers[1]) + 100 * (numbers[2] & 0x0f);
    seen.end_in_sight = m_bus.read8(0xc0d2) != 0;
    if (!seen.plays()){
        return seen;
    }

    //  The drawn columns: a ring of 32 in the tile map, of which "next" is the
    //  one that is drawn next, and its number in the level.
    const std::vector<uint8_t> map = m_bus.read(0x9800, 18 * 32);
    const std::vector<uint8_t> inside = m_bus.read(0xc800, 18 * 32);
    const int slot = (h(0xffe9) - 0x40) & 31;
    const int next = h(0xffe5) * 20 + h(0xffe6) - (h(0xffea) == 1 ? 1 : 0);
    const int drawn = seen.underground ? 20 : 27;
    seen.tiles.world = std::clamp(seen.world, 1, 4);
    seen.tiles.first = next - drawn;
    for (int column = 0; column < drawn; column++){
        const int at = (slot - drawn + column) & 31;
        Column tiles;
        Column things;
        for (int row = 0; row < 16; row++){
            const size_t place = (size_t)((row + 2) * 32 + at);
            tiles[(size_t)row] = map[place];
            things[(size_t)row] = inside[place];
        }
        seen.tiles.columns.push_back(tiles);
        seen.inside.push_back(things);
    }

    const int scroll = h(0xffa4);
    const int screen_x = mario[2];
    const int place = (scroll + screen_x - 8) & 0xff;
    //  Counted back from the next column to be drawn.
    const int behind = (slot - 1 - place / 8) & 31;
    seen.column = next - 1 - behind;

    Moving& moving = seen.mario;
    moving.x = seen.column * 8 + place % 8;
    moving.y = mario[1];
    moving.screen_x = screen_x;
    moving.follows = !seen.underground;
    moving.jump = std::min<int>(mario[7], 2);
    moving.height_index = mario[8] == 0xff ? -1 : std::min<int>(mario[8], HEIGHT_COUNT);
    moving.ground = mario[0x0a] != 0;
    moving.momentum = mario[0x0c];
    moving.direction = mario[0x0d];
    moving.pace = mario[0x0e];
    moving.half = mario[0x0f] & 1;
    moving.tall = seen.power == 2;
    moving.safe = seen.star > 0;
    moving.a_before = (h(0xff80) & 1) != 0;

    for (int number = 0; number < 10; number++){
        const uint8_t* object = &objects[(size_t)number * 16];
        if (object[0] == 0xff){
            continue;
        }
        Foe foe;
        foe.kind = object[0];
        foe.x = moving.x + (int)object[3] - screen_x;
        foe.y = object[2];
        foe.width = (object[0x0a] >> 4) & 7;
        foe.height = object[0x0a] & 0x0f;
        foe.right = (object[5] & 1) != 0;
        foe.down = (object[5] & 2) != 0;
        foe.speed_x = object[1] & 0x0f;
        foe.speed_y = object[1] >> 4;
        foe.delay = object[9] & 0x0f;
        foe.waited = object[9] >> 4;
        foe.flags = object[7];
        if (foe.speed_x >= 14 || foe.speed_y >= 14){
            //  Not a speed.
            foe.speed_x = foe.speed_y = 0;
        }
        const Kind* kind = kind_of(foe.kind);
        foe.platform = (object[0x0a] & 0x80) != 0 && (kind == nullptr || kind->manner == Manner::PLATFORM);
        foe.stomp = (object[0x0a] & 0x80) == 0 && beaten_by_a_jump(foe.kind);
        foe.harm = !foe.platform && touch_hurts(foe.kind);
        if (number == 9 || (kind != nullptr && kind->manner == Manner::ITEM)){
            foe.harm = foe.stomp = foe.platform = false;
            seen.items.push_back(foe);
        }else if (kind == nullptr || kind->manner != Manner::NOTHING){
            moving.foes.push_back(foe);
        }
    }
    return seen;
}

Tiles MarioLandExpert::far_tiles(const Seen& seen){
    Tiles ret = seen.tiles;
    //  Nothing more is drawn once the end is in sight.
    ret.whole = seen.end_in_sight && !seen.underground;
    if (seen.index != m_level_read){
        m_level_read = seen.index;
        m_level.clear();
        const uint16_t BANKS[4] = {2, 1, 3, 1};
        const int world = seen.index / 3;
        if (seen.index >= 0 && seen.index < 12){
            m_level = read_level(m_bus.read_bank(BANKS[world], 0x4000, 0x4000), seen.index);
        }
    }
    if (m_level.empty() || seen.underground){
        return ret;
    }
    //  What is drawn has to be the same, but for the blocks and coins Mario
    //  took: else this is another level than the program thinks.
    int same = 0;
    int all = 0;
    for (size_t column = 0; column < ret.columns.size(); column++){
        const int number = ret.first + (int)column;
        if (number < 0 || number >= (int)m_level.size()){
            continue;
        }
        for (size_t row = 0; row < 16; row++){
            all++;
            same += m_level[(size_t)number][row] == ret.columns[column][row] ? 1 : 0;
        }
    }
    if (all == 0 || same * 10 < all * 8){
        return ret;
    }
    for (int number = ret.end(); number < (int)m_level.size(); number++){
        ret.columns.push_back(m_level[(size_t)number]);
    }
    ret.whole = true;
    return ret;
}


std::string MarioLandExpert::status(const Seen& seen) const{
    std::string ret = "World " + std::to_string(seen.world) + "-" + std::to_string(seen.level);
    if (seen.underground){
        ret += ", in a room underground";
    }else{
        ret += ", tile " + std::to_string(seen.column - START_COLUMN);
        if (!m_level.empty() && seen.index == m_level_read){
            ret += " of " + std::to_string((int)m_level.size() - START_COLUMN);
        }
    }
    ret += ". Mario is ";
    ret += seen.power == 0 ? "small" : seen.power == 2 ? (seen.superball ? "big, with superballs (B throws one)" : "big") :
        seen.power == 1 ? "growing" : "just hurt (nothing can touch him for a moment)";
    if (seen.star > 0){
        ret += ", with the star";
    }
    if (!seen.shooter()){
        ret += seen.mario.stands() ? ", stands" : seen.mario.jump == 1 ? ", in the air going up" : ", in the air coming down";
        const Foe* under = nullptr;
        for (const Foe& foe : seen.mario.foes){
            if (foe.platform && seen.mario.y + 10 == foe.y - 8 * (foe.height - 1) &&
                seen.mario.x > foe.x - 3 && seen.mario.x < foe.x + 8 * foe.width + 3
            ){
                under = &foe;
            }
        }
        if (under != nullptr){
            const Kind* kind = kind_of(under->kind);
            ret += std::string(" on a ") + (kind == nullptr ? "platform" : kind->name);
        }
    }
    ret += "; " + std::to_string(seen.lives) + " lives, " + std::to_string(seen.coins) + " coins, time " +
        std::to_string(seen.time);
    if (seen.time < 60){
        ret += " (hurry)";
    }
    ret += ".";
    if (seen.paused){
        ret += " The game is paused: START goes on.";
    }
    return ret;
}

//  The ground from Mario on, in words: what is in the way of a walk.
std::string MarioLandExpert::ahead(const Seen& seen, const Tiles& tiles) const{
    const int FAR_TILES = 16;
    const int first = floor_eighth(seen.mario.x);
    int row = row_of(seen.mario.y + 11);
    //  In the air: the ground below him.
    while (row < 18 && !tiles.holds(first, row) && !tiles.holds(first + 1, row)){
        row++;
    }
    std::vector<std::string> found;
    const int feet = row_of(seen.mario.y + 11);
    if (row >= 18){
        found.push_back("no ground below Mario");
        row = feet;
    }else if (row > feet){
        found.push_back("the ground is " + count_words(row - feet, "tile", "tiles") + " below him");
    }
    int column = first + 1;
    while (column <= first + FAR_TILES && found.size() < 4){
        if (!tiles.knows(column)){
            if (column >= tiles.end() && !seen.underground && (!m_level.empty() || seen.end_in_sight)){
                found.push_back("the end of the level " + count_words(column - first, "tile", "tiles") + " ahead");
            }
            break;
        }
        const std::string where = count_words(column - first, "tile", "tiles") + " ahead";
        if (tiles.solid(column, row - 1)){
            int top = row - 1;
            while (top > 2 && tiles.solid(column, top - 1)){
                top--;
            }
            const uint8_t tile = tiles.at(column, top);
            const int height = row - top;
            std::string words = (tile == PIPE ? std::string("a pipe ") : std::string(height > 5 ? "a wall " : "a step ")) +
                count_words(height, "tile", "tiles") + " high " + where;
            if (tile == PIPE && seen.inside_at(column, top) != 0){
                words += " that leads somewhere (stand in its middle and hold DOWN)";
            }
            found.push_back(words);
            if (height > 5){
                break;
            }
            row = top;
            column++;
            continue;
        }
        if (tiles.holds(column, row)){
            if (tiles.at(column, row) == SPIKE){
                found.push_back("spikes " + where);
            }
            column++;
            continue;
        }
        //  Something above it to land on, or lower down?
        int lower = row + 1;
        while (lower < 18 && !tiles.holds(column, lower)){
            lower++;
        }
        if (lower < 18){
            found.push_back("a drop of " + count_words(lower - row, "tile", "tiles") + " " + where);
            row = lower;
            column++;
            continue;
        }
        int end = column + 1;
        int landing = -1;
        for (; end < column + 40 && tiles.knows(end); end++){
            for (int next = 3; next < 18; next++){
                if (tiles.holds(end, next) && !tiles.holds(end, next - 1) && next >= row - 6){
                    landing = next;
                    break;
                }
            }
            if (landing >= 0){
                break;
            }
        }
        std::string words = "a gap " + (landing < 0 ? std::string("wider than the program can see") : count_words(end - column, "tile", "tiles") + " wide") +
            " begins " + where;
        if (landing >= 0 && landing != row){
            words += " (the other side is " + count_words(std::abs(landing - row), "tile", "tiles") +
                (landing < row ? " higher)" : " lower)");
        }
        found.push_back(words);
        if (landing < 0){
            break;
        }
        row = landing;
        column = end + 1;
    }
    std::string ret = "Ground: ";
    if (found.empty()){
        return ret + "flat for " + std::to_string(std::max(0, column - first - 1)) + " tiles.";
    }
    for (size_t index = 0; index < found.size(); index++){
        ret += (index == 0 ? "" : ", then ") + found[index];
    }
    return ret + ".";
}

std::string place_words(const Seen& seen, int x, int width, int y){
    //  From his edge to the thing's edge.
    std::string ret;
    if (x > seen.mario.x + 6){
        ret = count_words((x - seen.mario.x - 6 + 7) / 8, "tile", "tiles") + " ahead";
    }else if (x + width < seen.mario.x - 6){
        ret = count_words((seen.mario.x - 6 - x - width + 7) / 8, "tile", "tiles") + " behind";
    }else{
        ret = "right where Mario is";
    }
    const int higher = (seen.mario.y + 2 - y + (seen.mario.y + 2 >= y ? 4 : -4)) / 8;
    if (higher != 0){
        ret += ", " + count_words(std::abs(higher), "tile", "tiles") + (higher > 0 ? " higher" : " lower");
    }
    return ret;
}

std::string MarioLandExpert::foes(const Seen& seen) const{
    std::vector<const Foe*> list;
    for (const Foe& foe : seen.mario.foes){
        list.push_back(&foe);
    }
    std::sort(list.begin(), list.end(), [&](const Foe* a, const Foe* b){
        return std::abs(a->x - seen.mario.x) < std::abs(b->x - seen.mario.x);
    });
    std::string ret;
    for (size_t index = 0; index < list.size() && index < 5; index++){
        const Foe& foe = *list[index];
        const Kind* kind = kind_of(foe.kind);
        ret += ret.empty() ? "Near: " : "; ";
        ret += kind == nullptr ? "something unknown (keep away)" : kind->name;
        ret += ", " + place_words(seen, foe.x, foe.width * 8, foe.y);
        if (foe.speed_x != 0 || foe.speed_y != 0){
            const bool comes = foe.right == (foe.x < seen.mario.x);
            ret += foe.speed_x == 0 ? (foe.down ? ", going down" : ", going up") : comes ? ", coming nearer" : ", going away";
        }
    }
    if (!ret.empty()){
        ret += ".";
    }
    for (const Foe& item : seen.items){
        const Kind* kind = kind_of(item.kind);
        if (kind != nullptr && kind->manner == Manner::ITEM){
            ret += std::string(ret.empty() ? "" : " ") + "Take it: " + kind->name + ", " +
                place_words(seen, item.x, item.width * 8, item.y) + ".";
        }
    }
    return ret;
}

//  The blocks with something in them, up to a dozen tiles ahead.
std::string MarioLandExpert::blocks(const Seen& seen) const{
    std::string ret;
    int count = 0;
    const int first = floor_eighth(seen.mario.x);
    const int feet = row_of(seen.mario.y + 11);
    for (int column = first - 3; column <= first + 14 && count < 3; column++){
        for (int row = 2; row < 18 && count < 3; row++){
            const uint8_t tile = seen.tiles.at(column, row);
            const uint8_t inside = seen.inside_at(column, row);
            if (tile != ITEM_BLOCK && tile != HIDDEN_BLOCK && tile != COIN_BLOCK && tile != BRICK){
                continue;
            }
            const char* what =
                inside == 0x28 ? "a mushroom or flower" : inside == 0x2a ? "a heart (a life)" : inside == 0x34 ? "a star" : nullptr;
            if (what == nullptr){
                continue;
            }
            const int away = column - first;
            ret += (ret.empty() ? "Blocks to hit from below: " : ", ") + std::string(what) + " " +
                (away == 0 ? std::string("above Mario") : count_words(std::abs(away), "tile", "tiles") + (away > 0 ? " ahead" : " behind")) +
                ", " + count_words(feet - row, "tile", "tiles") + " above his feet";
            if (tile == HIDDEN_BLOCK){
                ret += " (cannot be seen)";
            }
            count++;
        }
    }
    return ret.empty() ? ret : ret + ".";
}

std::string MarioLandExpert::sees(){
    const Seen seen = look();
    if (seen.demo && state_words(seen.state) == nullptr){
        return "The game shows a demo by itself: START goes to the title screen.";
    }
    if (const char* words = state_words(seen.state)){
        return std::string("Now: ") + words + ".";
    }
    if (seen.world < 1 || seen.world > 4 || seen.level < 1 || seen.level > 3 || seen.index > 11 || seen.mario.screen_x > 0xf0){
        return "";
    }
    const Tiles tiles = far_tiles(seen);
    std::string ret = status(seen);
    const auto add = [&](const std::string& text){
        if (!text.empty()){
            ret += "\n" + text;
        }
    };
    if (seen.shooter()){
        add("Mario steers a " + std::string(seen.world == 2 ? "submarine" : "plane") + ": use fly.");
    }else{
        add(ahead(seen, tiles));
    }
    add(foes(seen));
    if (!seen.shooter()){
        add(blocks(seen));
    }
    return ret;
}

std::string MarioLandExpert::advice(){
    const Seen seen = look();
    if (!seen.plays() || seen.index < 0 || seen.index > 11){
        return "";
    }
    const LevelNote& note = LEVEL_NOTES[seen.index];
    return std::string("Level ") + std::to_string(seen.index / 3 + 1) + "-" + std::to_string(seen.index % 3 + 1) + " (" +
        note.place + "): " + note.note;
}

std::string MarioLandExpert::what_happened(const Seen& before, const Seen& after) const{
    if (after.state >= 0x01 && after.state <= 0x04){
        return "Mario lost a life.";
    }
    if (const char* words = state_words(after.state)){
        return std::string("Now: ") + words + ".";
    }
    if (after.lives < before.lives){
        return "Mario lost a life.";
    }
    if (before.power == 2 && after.power != 2){
        return "Mario was hurt and is small now.";
    }
    return "";
}


PlayResult MarioLandExpert::run(const PlayCall& call, PlayConsole& console){
    const Seen seen = look();
    if (!seen.plays()){
        const char* words = state_words(seen.state);
        return tool_error(
            "Mario is not in a level that is played. Now: " + std::string(words == nullptr ? "a demo (START ends it)" : words) + "."
        );
    }
    if (seen.paused){
        return tool_error("The game is paused: press START first.");
    }
    if (call.name == "level_map"){
        return level_map(call);
    }
    if (call.name == "fly"){
        if (!seen.shooter()){
            return tool_error("Only for the levels 2-3 and 4-3. Here Mario walks: go_right.");
        }
        return fly(call, console);
    }
    if (seen.shooter()){
        if (call.name == "moves"){
            return moves(call, console);
        }
        return tool_error("Mario steers a submarine or a plane here: use fly, or moves.");
    }
    if (call.name == "jumps"){
        return jumps();
    }
    if (call.name == "moves"){
        return moves(call, console);
    }
    if (call.name == "go_right"){
        return go_right(call, console);
    }
    return tool_error("There is no tool \"" + call.name + "\".");
}


PlayResult MarioLandExpert::level_map(const PlayCall& call){
    const int tiles_ahead = ToolInput(call).integer("tiles_ahead", 24, 8, 60);
    const Seen seen = look();
    const Tiles tiles = far_tiles(seen);
    const int first = floor_eighth(seen.mario.x) - 4;
    const int last = std::min(floor_eighth(seen.mario.x) + tiles_ahead, tiles.end() - 1);

    std::vector<std::string> rows(18);
    for (int row = 2; row < 18; row++){
        for (int column = first; column <= last; column++){
            const uint8_t tile = tiles.at(column, row);
            const uint8_t inside = seen.inside_at(column, row);
            char letter = '.';
            if (!tiles.knows(column)){
                letter = ' ';
            }else if (tile == COIN){
                letter = 'c';
            }else if (tile == HIDDEN_BLOCK){
                letter = inside != 0 ? '?' : '.';
            }else if (tile == ITEM_BLOCK || tile == COIN_BLOCK){
                letter = '?';
            }else if (tile == BRICK){
                letter = 'B';
            }else if (tile == SPIKE){
                letter = 'x';
            }else if (tile == SWITCH){
                letter = 'S';
            }else if (tile >= 0x70 && tile <= 0x77){
                letter = 'P';
            }else if (tiles.solid(column, row)){
                letter = '#';
            }else if (tiles.holds(column, row)){
                letter = '=';
            }
            rows[(size_t)row] += letter;
        }
    }
    const auto put = [&](int x, int y, char letter){
        const int column = floor_eighth(x) - first;
        const int row = row_of(y);
        if (row >= 2 && row < 18 && column >= 0 && column < (int)rows[(size_t)row].size()){
            rows[(size_t)row][(size_t)column] = letter;
        }
    };
    for (const Foe& foe : seen.mario.foes){
        for (int part = 0; part < std::max(1, foe.width); part++){
            put(foe.x + part * 8, foe.y, foe.platform ? '-' : 'E');
        }
    }
    for (const Foe& item : seen.items){
        put(item.x, item.y, 'I');
    }
    put(seen.mario.x, seen.mario.y - 1, 'M');
    put(seen.mario.x, seen.mario.y + 7, 'M');

    std::string ret = "M Mario, # solid, = can be jumped through from below, P pipe, ? block with something in it, B brick, "
        "c coin, x spikes, S switch, E enemy, - platform, I item. Columns " + std::to_string(first - START_COLUMN) + " to " +
        std::to_string(last - START_COLUMN) + ", Mario in the fifth.\n";
    for (int row = 2; row < 18; row++){
        ret += rows[(size_t)row] + "\n";
    }
    return tool_result(ret);
}


//  "lands 7 tiles ahead, 2 higher, in 52 frames"
std::string landing_words(const Moving& from, const Tried& tried){
    const Moving& to = tried.after;
    const int tiles = (to.x - from.x + (to.x >= from.x ? 4 : -4)) / 8;
    std::string ret;
    if (to.won){
        return "reaches the end of the level or the switch";
    }
    if (to.lost){
        return "goes out of the part of the level that is drawn so far";
    }
    if (to.dead && !to.hurt){
        return "falls into the gap " + count_words(std::abs(tiles), "tile", "tiles") + (tiles >= 0 ? " ahead" : " behind");
    }
    if (to.stomped > 0){
        ret += "jumps on " + count_words(to.stomped, "enemy", "enemies") + ", ";
    }
    if (to.hurt){
        return ret + "touches an enemy or spikes " + count_words(std::abs(tiles), "tile", "tiles") + (tiles >= 0 ? " ahead" : " behind") +
            (to.dead ? " and loses a life" : " and is hurt");
    }
    if (!to.stands()){
        return ret + "is still in the air " + count_words(std::abs(tiles), "tile", "tiles") + (tiles >= 0 ? " ahead" : " behind") +
            " after " + std::to_string(to.frames - from.frames) + " frames";
    }
    ret += "lands " + (tiles == 0 ? std::string("where he is") : count_words(std::abs(tiles), "tile", "tiles") + (tiles > 0 ? " ahead" : " behind"));
    const int higher = (from.y - to.y) / 8;
    if (higher != 0){
        ret += ", " + std::to_string(std::abs(higher)) + (higher > 0 ? " higher" : " lower");
    }
    ret += ", after " + std::to_string(to.frames - from.frames) + " frames, " + std::to_string((tried.highest + 4) / 8) + " tiles up at most";
    if (edge_cost(to) > 0){
        ret += " (at the very edge)";
    }
    if (to.close){
        ret += ", but passes an enemy so closely that it may touch him";
    }
    return ret;
}

PlayResult MarioLandExpert::jumps(){
    const Seen seen = look();
    const Tiles tiles = far_tiles(seen);
    Moving start = seen.mario;
    start.tiles = &tiles;
    if (!start.stands()){
        return tool_error("Mario is in the air: a jump begins on the ground. (moves with an empty step waits.)");
    }
    start.a_before = false;
    std::string ret = "From here (A held for so many frames together with the rest, which stays held until he lands):\n";
    struct Way_{
        const char* name;
        bool right;
        bool left;
        bool run;
        bool run_up;
    };
    const Way_ WAYS[] = {
        {"RIGHT", true, false, false, false},
        {"RIGHT and B", true, false, true, false},
        {"RIGHT and B after 12 frames of running up", true, false, true, true},
        {"straight up", false, false, false, false},
        {"LEFT", false, true, false, false},
    };
    for (const Way_& way : WAYS){
        std::string line;
        for (const int hold : {1, 8, 16, 27}){
            if ((way.left || (!way.right && !way.left)) && hold != 27){
                continue;
            }
            Pad pad;
            pad.right = way.right;
            pad.left = way.left;
            pad.b = way.run;
            std::vector<Move> list;
            if (way.run_up){
                list.push_back(Move{pad, 12});
            }
            Pad jump = pad;
            jump.a = true;
            list.push_back(Move{jump, hold});
            list.push_back(Move{pad, 1});
            const Tried tried = try_moves(start, list, true);
            line += (line.empty() ? "" : "; ") + std::to_string(hold) + " frames: " + landing_words(start, tried);
        }
        ret += std::string("- ") + way.name + ": " + line + ".\n";
    }
    ret += "(Worked out by the game's rules from where the enemies are now; they can change their way.)";
    return tool_result(ret);
}

PlayResult MarioLandExpert::moves(const PlayCall& call, PlayConsole& console){
    const ToolInput input(call);
    std::string problem;
    const std::vector<PadStep> steps = input.steps("steps", 12, 1200, problem);
    if (!problem.empty()){
        return tool_error(problem);
    }
    const Seen before = look();
    const bool until = input.yes("until_he_stands", true) && !before.shooter();
    std::vector<Move> list;
    for (const PadStep& step : steps){
        Move move;
        move.frames = step.frames;
        for (const std::string& button : step.buttons){
            move.pad.right = move.pad.right || button == "RIGHT";
            move.pad.left = move.pad.left || button == "LEFT";
            move.pad.down = move.pad.down || button == "DOWN";
            move.pad.a = move.pad.a || button == "A";
            move.pad.b = move.pad.b || button == "B";
        }
        list.push_back(move);
    }

    std::string expected;
    std::vector<PadStep> played = steps;
    if (!before.shooter()){
        const Tiles tiles = far_tiles(before);
        Moving start = before.mario;
        start.tiles = &tiles;
        const Tried tried = try_moves(start, list, until);
        expected = "By the game's rules he " + landing_words(start, tried) + ".";
        if (input.yes("only_try", false)){
            return tool_result("Only a try, nothing was pressed. " + expected);
        }
        if (until && tried.moves.size() > list.size()){
            played.push_back(PadStep{buttons_of(tried.moves.back().pad), tried.moves.back().frames});
        }
    }else if (input.yes("only_try", false)){
        return tool_error("only_try is for the levels where Mario walks.");
    }

    ExactPad pad(console);
    pad.play(played);
    Seen after = look();
    if (until){
        std::vector<std::string> rest = played.back().buttons;
        rest.erase(std::remove(rest.begin(), rest.end(), "A"), rest.end());
        while (after.plays() && !after.mario.stands() && pad.frames() < 1500){
            pad.hold(rest, 2);
            after = look();
        }
    }
    const std::string happened = what_happened(before, after);
    if (!happened.empty()){
        return tool_result(happened + (expected.empty() ? "" : " (" + expected + ")"));
    }
    const int tiles = after.mario.x >= before.mario.x ? (after.mario.x - before.mario.x + 4) / 8 : -((before.mario.x - after.mario.x + 4) / 8);
    std::string ret = before.shooter() ? std::string("Done.") :
        "Done in " + std::to_string(pad.frames()) + " frames: Mario is " + count_words(std::abs(tiles), "tile", "tiles") +
        (tiles >= 0 ? " further" : " back") + " and " + (after.mario.stands() ? "stands" : "in the air") + ".";
    return tool_result(ret);
}

PlayResult MarioLandExpert::go_right(const PlayCall& call, PlayConsole& console){
    const int wanted = ToolInput(call).integer("tiles", 20, 2, 60);
    const int MOST_FRAMES = 3000;
    const Seen first = look();
    const int goal = first.mario.x + wanted * 8;
    ExactPad pad(console);
    Seen seen = first;
    int without_way = 0;
    int stuck = 0;
    int off = 0;
    int furthest = first.mario.x;
    //  What is held in the air.
    Pad flight;
    flight.right = true;
    flight.b = true;

    const auto ending = [&](const std::string& why){
        const int tiles = (seen.plays() ? seen.mario.x - first.mario.x : furthest - first.mario.x) / 8;
        std::string ret = why + " (" + count_words(std::abs(tiles), "tile", "tiles") + (tiles >= 0 ? " further than before, " : " back, ") +
            std::to_string(pad.frames() / 60) + " s.)";
        if (off > 2){
            ret += " Mario did not end up where the program had worked it out " + std::to_string(off) +
                " times: trust the picture more than the program here.";
        }
        return tool_result(ret);
    };

    while (true){
        const std::string happened = what_happened(first, seen);
        if (!happened.empty()){
            return ending(happened);
        }
        if (seen.shooter()){
            return ending("Mario steers a submarine or a plane now: use fly.");
        }
        if (seen.mario.x >= goal && seen.mario.stands()){
            return ending("There.");
        }
        if (pad.frames() > MOST_FRAMES){
            return ending("Stopped after a while, not there yet: call it again to go on.");
        }
        const Tiles tiles = far_tiles(seen);
        Moving start = seen.mario;
        start.tiles = &tiles;
        if (!start.stands()){
            //  In a jump, falling, or on the way up from an enemy: looked at again
            //  every few frames, because a platform or an enemy can move
            //  otherwise than expected.
            int frames = 0;
            const Pad held = pad_in_the_air(start, flight, frames);
            pad.hold(buttons_of(held), frames);
            seen = look();
            continue;
        }
        //  The program sees the enemies of the next screen only.
        int next_goal = std::min(goal, start.x + 18 * 8);
        if (!tiles.whole){
            next_goal = std::max(start.x + 1, std::min(next_goal, tiles.end() * 8 - 20));
        }
        const Way way = find_way_right(start, next_goal, 1200);
        const bool forward = way.found || way.end.x >= start.x + 24;
        if (!forward){
            without_way++;
            if (without_way > 8){
                return ending(
                    "No safe way further from here that the program finds. Look at the picture and level_map: a platform may come, "
                    "or a block, a lift or a pipe is needed."
                );
            }
            //  An enemy may go away, a platform come.
            pad.wait(20);
            seen = look();
            continue;
        }
        without_way = 0;
        //  Only the first parts, then look again: what the enemies do next is
        //  a guess.
        int expected_x = start.x;
        Moving expected = start;
        expected.a_before = false;
        std::vector<PadStep> steps;
        int frames = 0;
        bool jumps_now = false;
        if (seen.mario.a_before && !way.parts.empty() && way.parts.front().front().pad.a){
            //  A jump begins with A pressed anew.
            Move let_go = way.parts.front().front();
            let_go.pad.a = false;
            let_go.frames = 1;
            pad.play(steps_of({let_go}));
            seen = look();
            continue;
        }
        for (std::vector<Move> part : way.parts){
            if (part.size() > 1 && part.front().pad.a){
                //  Only the way up: the rest of the flight is steered.
                part.resize(1);
                jumps_now = true;
                flight = part.front().pad;
                flight.a = false;
            }
            for (const PadStep& step : steps_of(part)){
                steps.push_back(step);
            }
            const Tried again = try_moves(expected, part, false);
            expected = again.after;
            expected.a_before = false;
            expected_x = expected.x;
            frames = expected.frames - start.frames;
            if (jumps_now || frames >= 24){
                break;
            }
        }
        pad.play(steps);
        const int from_x = seen.mario.x;
        seen = look();
        if (seen.plays()){
            furthest = std::max(furthest, seen.mario.x);
            if (std::abs(seen.mario.x - expected_x) > 8){
                off++;
            }
            stuck = std::abs(seen.mario.x - from_x) < 2 ? stuck + 1 : 0;
            if (stuck > 12){
                return ending("Mario does not get further.");
            }
        }
    }
}

PlayResult MarioLandExpert::fly(const PlayCall& call, PlayConsole& console){
    const int seconds = ToolInput(call).integer("seconds", 15, 1, 40);
    const Seen first = look();
    ExactPad pad(console);
    Seen seen = first;
    const int SLICE = 4;
    const int AHEAD = 44;
    while (pad.frames() < seconds * 60){
        const std::string happened = what_happened(first, seen);
        if (!happened.empty()){
            return tool_result(happened + " (After " + std::to_string(pad.frames() / 60) + " s.)");
        }
        if (!seen.shooter()){
            return tool_result("Mario no longer steers it.");
        }
        const Tiles tiles = far_tiles(seen);
        const Moving& mario = seen.mario;

        //  Each direction for a while, then straight on: what it touches.
        struct Course{
            int x;
            int y;
        };
        double best = 1e9;
        Course chosen{0, 0};
        for (const Course& course : {Course{0, 0}, Course{0, -1}, Course{0, 1}, Course{1, 0}, Course{-1, 0},
            Course{1, -1}, Course{1, 1}, Course{-1, -1}, Course{-1, 1}}
        ){
            for (const int turning : {8, 24}){
                double cost = turning == 8 ? 0 : 0.5;
                //  In the level's pixels; the picture moves on by half a pixel
                //  a frame and takes him along.
                double x = mario.x;
                double y = mario.y;
                double on_screen = mario.screen_x;
                for (int frame = 1; frame <= AHEAD; frame++){
                    x += 0.5;
                    if (frame <= turning){
                        x += course.x;
                        on_screen += course.x;
                        y += course.y;
                    }
                    y = std::clamp(y, 48.0, 148.0);
                    const int at_x = (int)x;
                    const int at_y = (int)y;
                    for (const int height : {5, -3}){
                        if (tiles.solid(floor_eighth(at_x + 8), row_of(at_y + height)) ||
                            tiles.solid(floor_eighth(at_x - 4), row_of(at_y + height))
                        ){
                            //  Bricks can be shot away: a wall costs less the
                            //  further it is.
                            cost += 3.0 * (AHEAD - frame) / AHEAD;
                        }
                    }
                    for (const Foe& foe : mario.foes){
                        if (!foe.harm && !foe.platform){
                            continue;
                        }
                        const double times = (double)frame / (foe.delay + 1);
                        const double foe_x = foe.x + (foe.right ? 1 : -1) * foe.speed_x * times;
                        const double foe_y = foe.y + (foe.down ? 1 : -1) * foe.speed_y * times;
                        if (x + 9 >= foe_x && x - 9 < foe_x + 8 * foe.width && y - 7 < foe_y + 11 &&
                            y + 11 >= foe_y - 8 * (foe.height - 1)
                        ){
                            cost += 40.0 * (AHEAD + 10 - frame) / AHEAD;
                        }
                    }
                }
                on_screen = std::clamp(on_screen, 16.0, 160.0);
                //  At the left third of the screen, at the height of the nearest
                //  enemy ahead.
                cost += std::abs(on_screen - 48.0) * 0.05;
                double nearest = 1e9;
                double wanted_y = 96;
                for (const Foe& foe : mario.foes){
                    if (foe.x > mario.x + 16 && foe.x - mario.x < nearest && foe.harm){
                        nearest = foe.x - mario.x;
                        wanted_y = foe.y - 4 * (foe.height - 1);
                    }
                }
                cost += std::abs(y - wanted_y) * 0.03;
                if (cost < best){
                    best = cost;
                    chosen = course;
                }
            }
        }
        std::vector<std::string> held;
        if (chosen.x != 0){
            held.push_back(chosen.x > 0 ? "RIGHT" : "LEFT");
        }
        if (chosen.y != 0){
            held.push_back(chosen.y > 0 ? "DOWN" : "UP");
        }
        //  A shoots when it is pressed, and again and again while it is held.
        held.push_back("A");
        pad.hold(held, SLICE);
        seen = look();
    }
    const std::string happened = what_happened(first, seen);
    return tool_result(
        happened.empty() ? "Flew on for " + std::to_string(seconds) + " s; nothing happened to Mario." : happened
    );
}

}


std::unique_ptr<GameExpert> make_mario_land_expert(GameBus& bus, const CartridgeHeader& header){
    //  The first edition and the one after it. The program checks the level in
    //  the cartridge against the picture, and looks for the table of the
    //  enemies instead of knowing its place, because only the second one is
    //  documented.
    if (!header.game_boy || header.title != "SUPER MARIOLAND" || header.version > 1){
        return nullptr;
    }
    return std::make_unique<MarioLandExpert>(bus);
}


}
}
}
