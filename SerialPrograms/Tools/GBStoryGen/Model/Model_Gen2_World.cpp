/*  Game Boy Story Generator: Gold, Silver, Crystal: people and steps
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  After engine/overworld/map_objects.asm, movement.asm, npc_movement.asm,
 *  player_movement.asm and player_object.asm of the disassembly: every person
 *  has 40 bytes in the memory, and each round (2 frames) goes over all of them.
 *
 */

#include <stdlib.h>
#include <algorithm>
#include "Model_Gen2_Game.h"

namespace GBStoryGen{
namespace Gen2{


namespace{

const int STANDING = 0xff;

//  STEP_TYPE_
enum StepType{
    TYPE_RESET = 0, TYPE_FROM_MOVEMENT = 1, TYPE_NPC_WALK = 2, TYPE_SLEEP = 3, TYPE_STANDING = 4, TYPE_RESTORE = 5,
    TYPE_PLAYER_WALK = 6, TYPE_CONTINUE_WALK = 7, TYPE_NPC_JUMP = 8, TYPE_PLAYER_JUMP = 9, TYPE_TURN = 10, TYPE_BUMP = 11,
    TYPE_LONG = 12, TYPE_STRENGTH = 15,
};
//  SPRITEMOVEFN_
enum Function{
    FN_WALK_Y = 1, FN_WALK_X = 2, FN_WALK_XY = 3, FN_SPIN_SLOW = 4, FN_SPIN_FAST = 5, FN_STANDING = 6, FN_PAD = 7,
    FN_FOLLOW = 0x0f, FN_SCRIPT = 0x10, FN_STRENGTH = 0x11, FN_BIG = 0x15, FN_BOUNCE = 0x16, FN_SPIN_LEFT = 0x18, FN_SPIN_RIGHT = 0x19,
};
enum StepFlag{ FLAG_START = 0x80, FLAG_STOP = 0x40, FLAG_CONTINUE = 0x20, FLAG_MIDAIR = 0x10 };

const int CODE_SLEEP = 0x3e;        //  One round
const int CODE_END = 0x47;

const int SCREEN_WIDE = 12;
const int SCREEN_HIGH = 11;

}


//
//  Tiles
//

int Game::block_place(int x, int y) const{
    return m_at.wOverworldMapBlocks + ((y + 6) >> 1) * (get(m_at.wMapWidth) + 6) + ((x + 6) >> 1);
}
int Game::collision(int x, int y) const{
    if (x < -6 || y < -6 || x >= get(m_at.wMapWidth) * 2 + 6 || y >= get(m_at.wMapHeight) * 2 + 6){
        return 0xff;
    }
    const int block = get(block_place(x, y));
    const std::vector<uint8_t>& tiles = m_data->tilesets[(size_t)get(m_at.wMapTileset)].collision;
    const size_t at = (size_t)block * 4 + (size_t)((y & 1) * 2 + (x & 1));
    return block == 0 || at >= tiles.size() ? 0xff : tiles[at];
}
int Game::permission(int tile) const{
    return m_permissions[(size_t)(tile & 0xff)] & 0x0f;
}
int Game::facing_tile() const{
    return collision(player_x() + step_x(facing()), player_y() + step_y(facing()));
}
//  Tiles with a wall at a side: 0xb0 to 0xb7, in water 0xc0 to 0xc7.
int Game::wall_mask(int tile) const{
    if ((tile & 0xf0) != 0xb0 && (tile & 0xf0) != 0xc0){
        return 0;
    }
    const int R = 1 << RIGHT, L = 1 << LEFT, U = 1 << UP, D = 1 << DOWN;
    const int SIDES[8] = {R, L, U, D, D | R, D | L, U | R, U | L};
    return SIDES[tile & 7];
}
bool Game::may_leave(int way) const{
    const int back[4] = {UP, DOWN, RIGHT, LEFT};
    const int here = collision(player_x(), player_y());
    const int there = collision(player_x() + step_x(way), player_y() + step_y(way));
    return (wall_mask(here) >> way & 1) == 0 && (wall_mask(there) >> back[way] & 1) == 0;
}


//
//  People
//

int Game::body_of(int object) const{
    if (object < 0 || object >= 16){
        return -1;
    }
    const int number = listed(object, Listed::BODY);
    return number < 13 && get(m_at.wObjectMasks + object) != 0xff && body(number, Body::SPRITE) != 0 ? number : -1;
}
int Game::movement_data(int movement, int column) const{
    const size_t at = (size_t)(movement * 6 + column);
    return at < m_movement_data.size() ? m_movement_data[at] : 0;
}
int Game::body_at(int x, int y, int except) const{
    for (int c = 0; c < 13; c++){
        if (body(c, Body::SPRITE) == 0 || (body(c, Body::FLAGS1) & Body::EMOTE) != 0 || c == except){
            continue;
        }
        const int own_x = body(c, Body::X);
        const int own_y = body(c, Body::Y);
        if ((body(c, Body::PALETTE) & Body::BIG) != 0){
            if (x >= own_x && x < own_x + 2 && y >= own_y && y < own_y + 2){
                return c;
            }
        }else if (x == own_x && y == own_y){
            return c;
        }
        if (x == body(c, Body::LAST_X) && y == body(c, Body::LAST_Y)){
            return c;
        }
    }
    return -1;
}
void Game::delete_body(int number){
    const int object = body(number, Body::INDEX);
    for (int c = 0; c < Body::LENGTH; c++){
        body(number, c) = 0;
    }
    if (object < 16){
        listed(object, Listed::BODY) = 0xff;
    }
}

void Game::next_tile(int number){
    const int walking = body(number, Body::WALKING);
    const int speed = walking >> 2 & 3;
    body(number, Body::DURATION) = speed == 0 ? 16 : speed == 1 ? 8 : 4;
    body(number, Body::X) = (uint8_t)(body(number, Body::LAST_X) + step_x(walking & 3));
    body(number, Body::Y) = (uint8_t)(body(number, Body::LAST_Y) + step_y(walking & 3));
    body(number, Body::TILE) = (uint8_t)collision(body(number, Body::X) - 4, body(number, Body::Y) - 4);
    if (number == 0){
        m_dirty = true;
    }
}
void Game::start_step(int number, int speed_way){
    body(number, Body::WALKING) = (uint8_t)speed_way;
    if ((body(number, Body::FLAGS1) & Body::FIXED_FACING) == 0){
        body(number, Body::DIRECTION) = (uint8_t)((speed_way & 3) << 2);
    }
    next_tile(number);
}
void Game::finish_tile(int number){
    body(number, Body::LAST_X) = body(number, Body::X);
    body(number, Body::LAST_Y) = body(number, Body::Y);
    body(number, Body::LAST_TILE) = body(number, Body::TILE);
}
void Game::last_tile(int number){
    body(number, Body::X) = body(number, Body::LAST_X);
    body(number, Body::Y) = body(number, Body::LAST_Y);
}
void Game::end_walk(int number){
    for (int c = 0; c < 4; c++){
        body(number, Body::MOVE_INDEX + c) = 0;
    }
    body(number, Body::WALKING) = STANDING;
}
void Game::sleep(int number, int rounds){
    body(number, Body::DURATION) = (uint8_t)rounds;
    body(number, Body::STEP_TYPE) = TYPE_SLEEP;
    body(number, Body::ACTION) = 1;
    body(number, Body::WALKING) = STANDING;
}
void Game::reset_step(int number){
    body(number, Body::TILE) = (uint8_t)collision(body(number, Body::X) - 4, body(number, Body::Y) - 4);
    finish_tile(number);
    end_walk(number);
    body(number, Body::STEP_TYPE) = TYPE_FROM_MOVEMENT;
}
void Game::reset_object(int number){
    const int object = body(number, Body::INDEX);
    body(number, Body::MOVEMENT) = object < 16 ? listed(object, Listed::MOVEMENT) : (uint8_t)6;
    body(number, Body::STEP_TYPE) = TYPE_RESET;
}

bool Game::can_move(int number) const{
    const int flags = body(number, Body::FLAGS1);
    const int palette = body(number, Body::PALETTE);
    const int way = body(number, Body::WALKING) & 3;
    const int back[4] = {UP, DOWN, RIGHT, LEFT};
    if ((flags & Body::NOCLIP_TILES) == 0){
        const int tile = body(number, Body::TILE);
        const int wanted = (palette & Body::SWIMMING) != 0 ? 1 : 0;
        if (permission(tile) != wanted && (palette & 0x80) == 0){
            return false;
        }
        if ((wall_mask(body(number, Body::LAST_TILE)) >> way & 1) != 0 || (wall_mask(tile) >> back[way] & 1) != 0){
            return false;
        }
    }
    const int x = body(number, Body::X);
    const int y = body(number, Body::Y);
    if ((flags & Body::NOCLIP_OBJECTS) == 0 && body_at(x, y, number) >= 0){
        return false;
    }
    if ((flags & Body::MOVE_ANYWHERE) == 0){
        const int radius = body(number, Body::RADIUS);
        const int wide = radius & 15;
        const int high = radius >> 4;
        if ((wide != 0 && abs(x - body(number, Body::INIT_X)) == wide) || (high != 0 && abs(y - body(number, Body::INIT_Y)) == high)){
            return false;
        }
        const int left = get(m_at.wXCoord);
        const int top = get(m_at.wYCoord);
        if (x < left || x > left + 9 || y < top || y > top + 8){
            return false;
        }
    }
    return true;
}


//
//  One person, one round
//

void Game::step_body(int number){
    if (body(number, Body::SPRITE) == 0){
        return;
    }
    const auto seen = [&](int x, int y){
        const int column = x + 1 - get(m_at.wXCoord);
        const int row = y + 1 - get(m_at.wYCoord);
        return column >= 0 && column < SCREEN_WIDE && row >= 0 && row < SCREEN_HIGH;
    };
    uint8_t& flags2 = body(number, Body::FLAGS2);
    flags2 = (uint8_t)(flags2 & ~Body::OFF_SCREEN);
    if (!seen(body(number, Body::X), body(number, Body::Y))){
        flags2 = (uint8_t)(flags2 | Body::OFF_SCREEN);
        if (!seen(body(number, Body::INIT_X), body(number, Body::INIT_Y)) && (body(number, Body::FLAGS1) & Body::WONT_DELETE) == 0){
            delete_body(number);
            return;
        }
    }
    const bool frozen = (flags2 & Body::FROZEN) != 0;
    int type = body(number, Body::STEP_TYPE);
    if (type == TYPE_RESET){
        reset_step(number);
        type = TYPE_FROM_MOVEMENT;
    }
    if (frozen){
        return;
    }
    if (type == TYPE_FROM_MOVEMENT){
        body(number, Body::STEP_INDEX) = 0;
        from_movement(number);
        type = body(number, Body::STEP_TYPE);
        if (type == TYPE_RESET || type == TYPE_FROM_MOVEMENT || body(number, Body::SPRITE) == 0){
            return;
        }
    }
    run_step(number);
}

void Game::from_movement(int number){
    const auto wait_a_while = [&](bool slow){
        sleep(number, random(256) & (slow ? 0x7f : 0x1f));
    };
    const auto walk = [&](int way){
        start_step(number, way);
        if (can_move(number)){
            body(number, Body::ACTION) = 2;
            body(number, Body::STEP_TYPE) = TYPE_CONTINUE_WALK;
        }else{
            end_walk(number);
            last_tile(number);
            wait_a_while(true);
        }
    };
    const int function = movement_data(body(number, Body::MOVEMENT), 0);
    switch (function){
    case FN_WALK_Y:
        walk(random(2));
        return;
    case FN_WALK_X:
        walk(2 | random(2));
        return;
    case FN_WALK_XY:
        walk(random(4));
        return;
    case FN_SPIN_SLOW:
        face(number, random(4));
        wait_a_while(true);
        return;
    case FN_SPIN_FAST:{
        const int before = body(number, Body::DIRECTION) >> 2 & 3;
        const int way = random(4);
        face(number, way == before ? way ^ 3 : way);
        wait_a_while(false);
        return;
    }
    case FN_STANDING:
        last_tile(number);
        end_walk(number);
        body(number, Body::ACTION) = 1;
        body(number, Body::STEP_TYPE) = TYPE_RESTORE;
        return;
    case FN_PAD:
    case 0x0d:{
        const int code = get(m_at.wPlayerNextMovement);
        set(m_at.wPlayerNextMovement, CODE_SLEEP);
        (void)do_code(number, code, nullptr);
        return;
    }
    case FN_FOLLOW:{
        int code = CODE_SLEEP;
        const int length = get(m_at.wFollowerMovementQueueLength);
        if (length == 0 || length == 0xff){
            const int leader = get(m_at.wObjectFollow_Leader);
            if (leader >= 13 || body(leader, Body::SPRITE) == 0){
                set(m_at.wObjectFollow_Follower, 0xff);
                code = CODE_END;
            }
        }else{
            code = get(m_at.wFollowMovementQueue);
            for (int c = 0; c < length; c++){
                set(m_at.wFollowMovementQueue + c, get(m_at.wFollowMovementQueue + c + 1));
            }
            set(m_at.wFollowMovementQueue + length, 0xff);
            set(m_at.wFollowerMovementQueueLength, length - 1);
        }
        (void)do_code(number, code, nullptr);
        return;
    }
    case FN_SCRIPT:
        for (int c = 0; c < 200; c++){
            const size_t at = body(number, Body::MOVE_INDEX);
            const int code = at < m_moves.size() ? m_moves[at] : CODE_END;
            body(number, Body::MOVE_INDEX)++;
            if (!do_code(number, code, &m_moves)){
                break;
            }
        }
        return;
    case FN_STRENGTH:
        if (body(number, Body::MOVE_INDEX) == 0){
            uint8_t& flags2 = body(number, Body::FLAGS2);
            if ((body(number, Body::TILE) & 0xf7) == 0x60){
                body(number, Body::MOVE_INDEX) = 1;
            }else if ((flags2 & Body::BOULDER_MOVING) != 0){
                flags2 = (uint8_t)(flags2 & ~Body::BOULDER_MOVING);
                start_step(number, body(number, Body::RANGE) & 3);
                if (can_move(number)){
                    body(number, Body::STEP_TYPE) = TYPE_STRENGTH;
                    return;
                }
                last_tile(number);
            }
        }
        body(number, Body::WALKING) = STANDING;
        return;
    case FN_BIG:
    case FN_BOUNCE:
        end_walk(number);
        body(number, Body::STEP_TYPE) = TYPE_STANDING;
        return;
    case FN_SPIN_LEFT:
    case FN_SPIN_RIGHT:{
        const int LEFT_TURN[4] = {RIGHT, LEFT, DOWN, UP};
        const int RIGHT_TURN[4] = {LEFT, RIGHT, UP, DOWN};
        if (body(number, Body::MOVE_INDEX) == 0){
            end_walk(number);
        }else{
            const int before = body(number, Body::DIRECTION) >> 2 & 3;
            face(number, function == FN_SPIN_LEFT ? LEFT_TURN[before] : RIGHT_TURN[before]);
        }
        sleep(number, 16);
        body(number, Body::MOVE_INDEX) = 1;
        return;
    }
    default:
        return;
    }
}

void Game::run_step(int number){
    uint8_t& duration = body(number, Body::DURATION);
    uint8_t& type = body(number, Body::STEP_TYPE);
    uint8_t& index = body(number, Body::STEP_INDEX);
    const auto step_flags = [&](int flags){ set(m_at.wPlayerStepFlags, get(m_at.wPlayerStepFlags) | flags); };
    const auto player_step = [&]{
        set(m_at.wPlayerStepDirection, body(number, Body::WALKING) & 3);
        step_flags(FLAG_CONTINUE);
    };
    switch (type){
    case TYPE_NPC_WALK:
        if (--duration == 0){
            finish_tile(number);
            body(number, Body::WALKING) = STANDING;
            type = TYPE_FROM_MOVEMENT;
        }
        break;
    case TYPE_CONTINUE_WALK:
        if (--duration == 0){
            finish_tile(number);
            sleep(number, random(256) & 0x7f);
        }
        break;
    case TYPE_SLEEP:
        body(number, Body::WALKING) = STANDING;
        if (--duration == 0){
            type = TYPE_FROM_MOVEMENT;
        }
        break;
    case TYPE_RESTORE:
        if (index == 0){
            const int object = body(number, Body::INDEX);
            body(number, Body::DIRECTION) = (uint8_t)((movement_data(object < 16 ? listed(object, Listed::MOVEMENT) : 6, 1) & 3) << 2);
            index = 1;
        }
        body(number, Body::WALKING) = STANDING;
        break;
    case TYPE_STANDING:
        body(number, Body::WALKING) = STANDING;
        break;
    case TYPE_PLAYER_WALK:
        if (index == 0){
            step_flags(FLAG_START);
            index = 1;
        }
        player_step();
        if (--duration == 0){
            step_flags(FLAG_STOP);
            finish_tile(number);
            body(number, Body::WALKING) = STANDING;
            type = TYPE_FROM_MOVEMENT;
        }
        break;
    case TYPE_NPC_JUMP:
        if (--duration == 0){
            finish_tile(number);
            if (index == 0){
                next_tile(number);
                index = 1;
            }else{
                type = TYPE_FROM_MOVEMENT;
            }
        }
        break;
    case TYPE_PLAYER_JUMP:
        if (index == 2){
            next_tile(number);
        }
        if (index == 0 || index == 2){
            step_flags(FLAG_START);
            index++;
        }
        player_step();
        if (--duration == 0){
            step_flags(FLAG_STOP | (index == 1 ? FLAG_MIDAIR : 0));
            finish_tile(number);
            if (index == 1){
                index = 2;
            }else{
                type = TYPE_FROM_MOVEMENT;
            }
        }
        break;
    case TYPE_TURN:
        if (index == 0){
            body(number, Body::WALKING) = STANDING;
            duration = 2;
            index = 1;
        }
        if (--duration == 0){
            if (index == 1){
                body(number, Body::DIRECTION) = body(number, Body::TURN_TO);
                duration = 2;
                index = 2;
            }else{
                type = TYPE_FROM_MOVEMENT;
            }
        }
        break;
    case TYPE_BUMP:
    case TYPE_LONG:
        if (--duration == 0){
            type = TYPE_FROM_MOVEMENT;
        }
        break;
    case TYPE_STRENGTH:
        if (--duration == 0){
            const int object = body(number, Body::INDEX);
            if (object < 16){
                listed(object, Listed::X) = body(number, Body::X);
                listed(object, Listed::Y) = body(number, Body::Y);
            }
            finish_tile(number);
            body(number, Body::WALKING) = STANDING;
            type = TYPE_FROM_MOVEMENT;
        }
        break;
    default:
        type = TYPE_FROM_MOVEMENT;
        break;
    }
}

//  One command of a movement (engine/overworld/movement.asm).
bool Game::do_code(int number, int code, const std::vector<uint8_t>* codes){
    //  Who follows the player does the same, one step later.
    const int follower = get(m_at.wObjectFollow_Follower);
    if (follower != 0xff && get(m_at.wObjectFollow_Leader) == number && code != CODE_SLEEP && code != CODE_END && code != 0x4b && code != 0x50 && code >= 8){
        const int length = (get(m_at.wFollowerMovementQueueLength) + 1) & 0xff;
        set(m_at.wFollowerMovementQueueLength, length);
        set(m_at.wFollowMovementQueue + length, code);
    }
    const auto more = [&]{
        const size_t at = body(number, Body::MOVE_INDEX);
        body(number, Body::MOVE_INDEX)++;
        return codes != nullptr && at < codes->size() ? (int)(*codes)[at] : 1;
    };
    const auto walk = [&](int speed){
        start_step(number, speed << 2 | (code & 3));
        body(number, Body::ACTION) = 2;
        body(number, Body::STEP_TYPE) = number == 0 ? TYPE_PLAYER_WALK : TYPE_NPC_WALK;
        return false;
    };
    const auto jump = [&](int speed){
        start_step(number, speed << 2 | (code & 3));
        body(number, Body::STEP_TYPE) = number == 0 ? TYPE_PLAYER_JUMP : TYPE_NPC_JUMP;
        return false;
    };
    const auto end = [&]{
        const int object = body(number, Body::INDEX);
        body(number, Body::MOVEMENT) = object < 16 ? listed(object, Listed::MOVEMENT) : (uint8_t)6;
        body(number, Body::MOVE_INDEX) = 0;
        set(m_at.wStateFlags, get(m_at.wStateFlags) & 0x7f);
    };
    uint8_t& flags = body(number, Body::FLAGS1);
    if (code < 0x38){
        switch (code >> 2){
        case 0:
            face(number, code & 3);
            body(number, Body::ACTION) = 1;
            body(number, Body::WALKING) = STANDING;
            return false;
        case 1:
            body(number, Body::TURN_TO) = (uint8_t)((code & 3) << 2);
            body(number, Body::STEP_TYPE) = TYPE_TURN;
            return false;
        case 2: case 5: case 8: return walk(0);
        case 3: case 6: case 9: return walk(1);
        case 4: case 7: case 10: return walk(2);
        case 11: return jump(0);
        case 12: return jump(1);
        default: return jump(2);
        }
    }
    switch (code){
    case 0x38: flags = (uint8_t)(flags & ~Body::SLIDING); return true;
    case 0x39: flags = (uint8_t)(flags | Body::SLIDING); return true;
    case 0x3a: flags = (uint8_t)(flags & ~Body::FIXED_FACING); return true;
    case 0x3b: flags = (uint8_t)(flags | Body::FIXED_FACING); return true;
    case 0x3c: flags = (uint8_t)(flags & ~Body::INVISIBLE); return true;
    case 0x3d: flags = (uint8_t)(flags | Body::INVISIBLE); return true;
    case 0x46:
        sleep(number, more());
        return false;
    case CODE_END:
        end();
        body(number, Body::STEP_TYPE) = TYPE_FROM_MOVEMENT;
        return false;
    case 0x48:{
        const int rounds = more();
        end();
        sleep(number, rounds);
        return false;
    }
    case 0x49:
        delete_body(number);
        if (get(m_at.wObjectFollow_Leader) == number){
            set(m_at.wObjectFollow_Leader, 0xff);
        }
        set(m_at.wStateFlags, get(m_at.wStateFlags) & 0x7f);
        return false;
    case 0x4a:
        body(number, Body::MOVE_INDEX) = 0;
        return true;
    case 0x4b:
        body(number, Body::STEP_TYPE) = TYPE_STANDING;
        set(m_at.wStateFlags, get(m_at.wStateFlags) & 0x7f);
        return false;
    case 0x4c: case 0x4d: case 0x4e: case 0x59:
        //  Spinning away, landing: only their time matters.
        sleep(number, code == 0x4d ? 48 : code == 0x59 ? 16 : 32);
        return false;
    case 0x4f: case 0x57: case 0x58:
        sleep(number, more());
        return false;
    case 0x50:
        body(number, Body::DURATION) = 1;
        body(number, Body::STEP_TYPE) = TYPE_BUMP;
        body(number, Body::WALKING) = STANDING;
        return false;
    case 0x51:
        sleep(number, 8);
        return false;
    case 0x52:
        body(number, Body::STEP_TYPE) = TYPE_FROM_MOVEMENT;
        return false;
    case 0x53: case 0x54:
        return true;
    case 0x55:
        (void)more();
        return true;
    case 0x56:
        sleep(number, 24);
        return false;
    default:
        if (code >= CODE_SLEEP && code < 0x46){
            sleep(number, code - CODE_SLEEP + 1);
            return false;
        }
        end();
        return false;
    }
}

//  The commands of macros/scripts/movement.asm as the game's numbers.
std::vector<uint8_t> Game::movement_codes(int line) const{
    static const std::unordered_map<std::string_view, int> WAYS = {
        {"turn_head", 0x00}, {"turn_step", 0x04}, {"slow_step", 0x08}, {"step", 0x0c}, {"big_step", 0x10}, {"slow_slide_step", 0x14},
        {"slide_step", 0x18}, {"fast_slide_step", 0x1c}, {"turn_away", 0x20}, {"turn_in", 0x24}, {"turn_waterfall", 0x28},
        {"slow_jump_step", 0x2c}, {"jump_step", 0x30}, {"fast_jump_step", 0x34},
    };
    static const std::unordered_map<std::string_view, int> ALONE = {
        {"remove_sliding", 0x38}, {"set_sliding", 0x39}, {"remove_fixed_facing", 0x3a}, {"fix_facing", 0x3b}, {"show_object", 0x3c},
        {"hide_object", 0x3d}, {"step_end", 0x47}, {"remove_object", 0x49}, {"step_loop", 0x4a}, {"step_stop", 0x4b}, {"step_resume", 0x4b},
        {"teleport_from", 0x4c}, {"teleport_to", 0x4d}, {"skyfall", 0x4e}, {"step_bump", 0x50}, {"fish_got_bite", 0x51},
        {"fish_cast_rod", 0x52}, {"hide_emote", 0x53}, {"show_emote", 0x54}, {"tree_shake", 0x56}, {"skyfall_top", 0x59},
    };
    static const std::unordered_map<std::string_view, int> COUNTED = {
        {"step_wait_end", 0x48}, {"step_dig", 0x4f}, {"step_shake", 0x55}, {"rock_smash", 0x57}, {"return_dig", 0x58},
    };
    std::vector<uint8_t> ret;
    for (int c = line; c >= 0 && c < text().size() && ret.size() < 250; c++){
        const std::string_view word = text().line(c).word;
        const std::vector<std::string> arguments = text().arguments(c);
        const int first = arguments.empty() || arguments[0].empty() ? 0 : (int)value(arguments[0]);
        if (word.empty()){
            continue;
        }
        if (const auto way = WAYS.find(word); way != WAYS.end()){
            ret.push_back((uint8_t)(way->second + first));
        }else if (const auto alone = ALONE.find(word); alone != ALONE.end()){
            ret.push_back((uint8_t)alone->second);
            if (alone->second == 0x47 || alone->second == 0x49 || alone->second == 0x4a || alone->second == 0x4b){
                break;
            }
        }else if (const auto counted = COUNTED.find(word); counted != COUNTED.end()){
            ret.push_back((uint8_t)counted->second);
            ret.push_back((uint8_t)first);
            if (counted->second == 0x48){
                break;
            }
        }else if (word == "step_sleep"){
            if (first <= 8){
                ret.push_back((uint8_t)(CODE_SLEEP + first - 1));
            }else{
                ret.push_back(0x46);
                ret.push_back((uint8_t)first);
            }
        }else{
            //  (The next thing in the file: the movement had no end of its own.)
            break;
        }
    }
    return ret;
}


//
//  All of them
//

void Game::overworld_step(){
    set(m_at.wPlayerStepFlags, 0);
    set(m_at.wPlayerStepDirection, STANDING);
    for (int c = 0; c < 13; c++){
        step_body(c);
    }
    if ((get(m_at.wPlayerStepFlags) & FLAG_STOP) != 0){
        const int way = get(m_at.wPlayerStepDirection);
        if (way < 4){
            set(m_at.wXCoord, get(m_at.wXCoord) + step_x(way));
            set(m_at.wYCoord, get(m_at.wYCoord) + step_y(way));
        }
        enter_range();
    }
}
void Game::check_player_state(){
    const int flags = get(m_at.wPlayerStepFlags);
    bool on = true;
    if ((flags & FLAG_CONTINUE) != 0){
        on = (flags & FLAG_STOP) != 0 && (flags & FLAG_MIDAIR) == 0;
        if (on){
            set(m_at.wEnabledPlayerEvents, 0xff);
        }
    }
    set(m_at.wMapEventStatus, on ? 0 : 1);
}
Task<void> Game::pass(int rounds){
    for (int c = 0; c < rounds; c++){
        overworld_step();
        co_await Frames{2};
    }
}

void Game::freeze(int number, bool on){
    if (number >= 0 && body(number, Body::SPRITE) != 0){
        uint8_t& flags = body(number, Body::FLAGS2);
        flags = (uint8_t)(on ? flags | Body::FROZEN : flags & ~Body::FROZEN);
    }
}
void Game::freeze_all(bool on){
    for (int c = 0; c < 13; c++){
        freeze(c, on);
    }
}
void Game::stop_follow(){
    set(m_at.wObjectFollow_Leader, 0xff);
    const int follower = get(m_at.wObjectFollow_Follower);
    if (follower < 13){
        reset_object(follower);
        set(m_at.wObjectFollow_Follower, 0xff);
    }
}
void Game::follow(int leader, int follower){
    const int first = body_of(leader);
    const int second = body_of(follower);
    if (first < 0){
        return;
    }
    set(m_at.wObjectFollow_Leader, first);
    const int before = get(m_at.wObjectFollow_Follower);
    if (before < 13){
        reset_object(before);
        set(m_at.wObjectFollow_Follower, 0xff);
    }
    if (second < 0){
        return;
    }
    body(second, Body::MOVEMENT) = (uint8_t)number("SPRITEMOVEDATA_FOLLOWING");
    body(second, Body::STEP_TYPE) = TYPE_RESET;
    set(m_at.wObjectFollow_Follower, second);
    const int x = body(first, Body::X) - body(second, Body::X);
    const int y = body(first, Body::Y) - body(second, Body::Y);
    if (x == 0 && y == 0){
        set(m_at.wFollowerMovementQueueLength, 0xff);
        return;
    }
    set(m_at.wFollowMovementQueue, 0x0c + (x < 0 ? LEFT : x > 0 ? RIGHT : y < 0 ? UP : DOWN));
    set(m_at.wFollowerMovementQueueLength, 0);
}


//
//  Coming into sight
//

void Game::place_body(int number, int object){
    for (int c = 0; c < Body::LENGTH; c++){
        body(number, c) = 0;
    }
    const int movement = listed(object, Listed::MOVEMENT);
    listed(object, Listed::BODY) = (uint8_t)number;
    body(number, Body::SPRITE) = listed(object, Listed::SPRITE);
    body(number, Body::INDEX) = (uint8_t)object;
    body(number, Body::MOVEMENT) = (uint8_t)movement;
    body(number, Body::DIRECTION) = (uint8_t)((movement_data(movement, 1) & 3) << 2);
    body(number, Body::ACTION) = (uint8_t)movement_data(movement, 2);
    body(number, Body::FLAGS1) = (uint8_t)movement_data(movement, 3);
    body(number, Body::FLAGS2) = (uint8_t)movement_data(movement, 4);
    body(number, Body::PALETTE) = (uint8_t)movement_data(movement, 5);
    body(number, Body::X) = body(number, Body::INIT_X) = listed(object, Listed::X);
    body(number, Body::Y) = body(number, Body::INIT_Y) = listed(object, Listed::Y);
    body(number, Body::LAST_X) = body(number, Body::X);
    body(number, Body::LAST_Y) = body(number, Body::Y);
    body(number, Body::STEP_TYPE) = TYPE_RESET;
    body(number, Body::WALKING) = STANDING;
    const int radius = listed(object, Listed::RADIUS);
    body(number, Body::RADIUS) = (uint8_t)(((radius + 1) & 0x0f) | ((radius + 0x10) & 0xf0));
    body(number, Body::RANGE) = listed(object, Listed::SIGHT);
    if ((get(m_at.wStateFlags) & 0x80) != 0){
        body(number, Body::FLAGS2) = (uint8_t)(body(number, Body::FLAGS2) | Body::FROZEN);
    }
}
void Game::add_body(int object){
    if (get(m_at.wObjectMasks + object) == 0xff){
        return;
    }
    for (int c = 1; c < 13; c++){
        if (body(c, Body::SPRITE) == 0){
            place_body(c, object);
            return;
        }
    }
}
void Game::show_objects(){
    for (int c = 1; c < 16; c++){
        const int column = listed(c, Listed::X) + 1 - get(m_at.wXCoord);
        const int row = listed(c, Listed::Y) + 1 - get(m_at.wYCoord);
        if (listed(c, Listed::SPRITE) != 0 && listed(c, Listed::BODY) == 0xff && column >= 0 && column < SCREEN_WIDE && row >= 0 && row < SCREEN_HIGH){
            add_body(c);
        }
    }
}
//  Those of the row or column that a step brought near.
void Game::enter_range(){
    const int way = get(m_at.wPlayerStepDirection);
    const int left = get(m_at.wXCoord);
    const int top = get(m_at.wYCoord);
    for (int c = 1; c < 16; c++){
        if (listed(c, Listed::SPRITE) == 0 || listed(c, Listed::BODY) != 0xff){
            continue;
        }
        const int x = listed(c, Listed::X);
        const int y = listed(c, Listed::Y);
        const bool in_row = x + 1 >= left && x + 1 - left < SCREEN_WIDE;
        const bool in_column = y + 1 >= top && y + 1 - top < SCREEN_HIGH;
        if ((way == UP && y == top - 1 && in_row) || (way == DOWN && y == top + 9 && in_row) ||
            (way == LEFT && x == left - 1 && in_column) || (way == RIGHT && x == left + 10 && in_column)
        ){
            add_body(c);
        }
    }
}
bool Game::hour_shows(int from, int to) const{
    if (from == 0xff){
        return to == 0xff || (to & 1 << time_of_day()) != 0;
    }
    const int hour = get(m_at.hHours);
    if (from == to){
        return true;
    }
    return from < to ? hour >= from && hour <= to : hour >= from || hour <= to;
}
void Game::load_masks(){
    for (int c = 1; c < 16; c++){
        const int flag = get16(m_at.wMapObjects + c * Listed::LENGTH + Listed::FLAG);
        const bool there = listed(c, Listed::SPRITE) != 0 && hour_shows(listed(c, Listed::HOUR1), listed(c, Listed::HOUR2)) && (flag == 0xffff || !event(flag));
        set(m_at.wObjectMasks + c, there ? 0 : 0xff);
    }
    set(m_at.wObjectMasks, 0);
}


//
//  The player's steps
//

void Game::do_player_step(int kind, int way){
    const int CODES[] = {0x08, 0x0c, 0x10, 0x30, 0x1c, 0x04};       //  Slow, walk, bike, ledge, ice, turn
    set(m_at.wPlayerNextMovement, CODES[kind] + way);
    set(m_at.wPlayerTurningDirection, 0x80 | way);
}
void Game::stop_player(){
    if (get(m_at.wPlayerNextMovement) != CODE_SLEEP){
        set(m_at.wPlayerNextMovement, CODE_SLEEP);
        set(m_at.wPlayerTurningDirection, 0);
    }
}
int Game::player_movement(){
    enum{ SLOW, WALK, BIKE, LEDGE, ICE, TURN };
    enum{ NORMAL, WARP, TURNED, FORCED, FINISH, CONTINUE, EXIT_WATER, JUMP };
    const int state = get(m_at.wPlayerState);
    const int bike_flags = get(m_at.wBikeFlags);
    const int tile = body(0, Body::TILE);
    const bool ice = tile == 0x23 || tile == 0x2b;
    const int DOWNHILL = 1 << number("BIKEFLAGS_DOWNHILL_F");

    int keys = m_kept.down;
    if ((bike_flags & DOWNHILL) != 0 && (keys & 0xf0) == 0){
        keys |= PAD_DOWN;
    }
    if (get(m_at.wPlayerTurningDirection) != 0 && ice){
        const int PADS[4] = {PAD_DOWN, PAD_UP, PAD_LEFT, PAD_RIGHT};
        keys = (keys & 0x0f) | PADS[get(m_at.wPlayerTurningDirection) & 3];
    }
    const int way = (keys & PAD_DOWN) != 0 ? DOWN : (keys & PAD_UP) != 0 ? UP : (keys & PAD_LEFT) != 0 ? LEFT : (keys & PAD_RIGHT) != 0 ? RIGHT : -1;

    //  Tiles that move the player themselves.
    if (tile == 0x24 || tile == 0x2c){
        return FORCED;
    }
    int pushed = -1;
    if ((tile & 0xf0) == 0x30){
        const int WAYS[4] = {RIGHT, LEFT, UP, DOWN};
        pushed = WAYS[tile & 3];
    }else if ((tile & 0xf0) == 0x40){
        const int WAYS[8] = {-1, RIGHT, LEFT, UP, DOWN, -1, -1, -1};
        pushed = WAYS[tile & 7];
    }else if ((tile & 0xf0) == 0x50){
        const int WAYS[8] = {RIGHT, LEFT, UP, DOWN, -1, -1, -1, -1};
        pushed = WAYS[tile & 7];
    }else if (tile == 0x71 || tile == 0x79 || tile == 0x7a || tile == 0x7b){
        pushed = DOWN;
    }
    if (pushed >= 0){
        do_player_step(WALK, pushed);
        return CONTINUE;
    }
    if (get(m_at.wPlayerTurningDirection) == 0 && way >= 0 && way != facing()){
        do_player_step(TURN, way);
        return TURNED;
    }

    const auto stand = [&]{
        set(m_at.wPlayerTurningDirection, 0);
        set(m_at.wPlayerNextMovement, CODE_SLEEP);
        return (int)NORMAL;
    };
    if (way < 0){
        return stand();
    }
    const bool surfs = state == 4 || state == 8;
    const int there = collision(player_x() + step_x(way), player_y() + step_y(way));
    const int kind = permission(there);
    const int person = body_at(body(0, Body::X) + step_x(way), body(0, Body::Y) + step_y(way), 0);
    bool open = may_leave(way) && (kind == 0 || (surfs && kind == 1));
    if (open && person >= 0){
        open = false;
        if ((bike_flags & 1 << number("BIKEFLAGS_STRENGTH_ACTIVE_F")) != 0 && body(person, Body::WALKING) == STANDING && (body(person, Body::PALETTE) & Body::STRENGTH_BOULDER) != 0){
            body(person, Body::FLAGS2) = (uint8_t)(body(person, Body::FLAGS2) | Body::BOULDER_MOVING);
            body(person, Body::RANGE) = (uint8_t)((body(person, Body::RANGE) & 0xfc) | way);
        }
    }
    if (open){
        if (surfs){
            do_player_step(WALK, way);
            if (kind == 0){
                set(m_at.wPlayerState, 0);
                return EXIT_WATER;
            }
            return FINISH;
        }
        if (ice){
            do_player_step(ICE, way);
            return FINISH;
        }
        const bool uphill = (bike_flags & DOWNHILL) != 0 && way != DOWN;
        do_player_step(state == 1 && !uphill ? BIKE : WALK, way);
        return FINISH;
    }
    bool edge = false;
    if (!surfs){
        if ((tile & 0xf0) == 0xa0){
            const int R = 1 << RIGHT, L = 1 << LEFT, U = 1 << UP, D = 1 << DOWN;
            const int LEDGES[8] = {R, L, U, D, R | D, D | L, U | R, U | L};
            if ((LEDGES[tile & 7] >> way & 1) != 0){
                do_player_step(LEDGE, way);
                return JUMP;
            }
        }
        const int CARPETS[4] = {0x70, 0x78, 0x76, 0x7e};
        if (tile == CARPETS[way]){
            edge = true;
            const int warp = way == facing() ? warp_here() : 0;
            if (warp > 0 && use_warp(warp)){
                (void)stand();
                return WARP;
            }
        }
    }
    (void)edge;
    set(m_at.wPlayerTurningDirection, 0);
    set(m_at.wPlayerNextMovement, 0x50);
    return NORMAL;
}


}
}
