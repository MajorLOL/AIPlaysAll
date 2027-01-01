/*  Game Boy Story Generator: the model of Pokemon Red, Blue and Yellow
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The overworld: the loop that walks the player over a map, what stops a step
 *  and what a step brings, doors, connections, boulders, and the maps as they
 *  are loaded from the cartridge.
 *
 */

#include <algorithm>
#include "Model_Gen1.h"

namespace GBStoryGen{
namespace Gen1{


namespace{

//  wPlayerDirection has a bit for each direction, the people have a number.
const int WAY_RIGHT = 1;
const int WAY_LEFT = 2;
const int WAY_DOWN = 4;
const int WAY_UP = 8;

int facing_of(int way){ return way == WAY_DOWN ? FACE_DOWN : way == WAY_UP ? FACE_UP : way == WAY_LEFT ? FACE_LEFT : FACE_RIGHT; }

const int STAY = 0xff;
const int WALK = 0xfe;
const int BOULDER = 0x10;

}


// ---------------------------------------------------------------------------
//  Places
// ---------------------------------------------------------------------------

int Game::block_at(int x, int y) const{
    return ram(wOverworldMap + ((y + 6) >> 1) * (ram(wCurMapWidth) + 6) + ((x + 6) >> 1));
}
//  "right" and "down": 0 or 1, of the four tiles where somebody stands.
int Game::tile_in_block(int x, int y, int right, int down) const{
    const int from = little(wTilesetBlocksPtr) + block_at(x, y) * 16 +
        ((y & 1) * 2 + down) * 4 + (x & 1) * 2 + right;
    return m_source.rom(ram(wTilesetBank), from);
}
int Game::tile_in_map(int x, int y) const{ return tile_in_block(x, y, 0, 1); }

Spot Game::in_front(int steps) const{
    Spot spot = here();
    switch (facing()){
    case FACE_DOWN: spot.y += steps; break;
    case FACE_UP: spot.y -= steps; break;
    case FACE_LEFT: spot.x -= steps; break;
    default: spot.x += steps; break;
    }
    return spot;
}
Spot Game::person_at(int number) const{
    return Spot{ram(person_address2(number, 5)) - 4, ram(person_address2(number, 4)) - 4};
}
bool Game::person_hidden(int number) const{
    for (int at = wToggleableObjectList; ram(at) != 0xff; at += 2){
        if (ram(at) == number){
            const int flag = ram(at + 1);
            return ((ram(wToggleableObjectFlags + flag / 8) >> (flag % 8)) & 1) != 0;
        }
    }
    return false;
}
void Game::put_view_pointer(){
    const int stride = ram(wCurMapWidth) + 6;
    const int x = ram(wXCoord);
    const int y = ram(wYCoord);
    ram(wXBlockCoord) = (uint8_t)(x & 1);
    ram(wYBlockCoord) = (uint8_t)(y & 1);
    set_little(wCurrentTileBlockMapViewPointer, wOverworldMap + ((y + 2) >> 1) * stride + ((x + 2) >> 1));
    show_map();
}
void Game::replace_block(int block_x, int block_y, int block){
    ram(wOverworldMap + (block_y + 3) * (ram(wCurMapWidth) + 6) + block_x + 3) = (uint8_t)block;
    show_map();
}
bool Game::outside_map(int map) const{ return map < c("FIRST_INDOOR_MAP"); }


bool Game::passable(int tile){
    const int bank = m_source.label("Overworld_Coll").bank;
    const int list = little(wTilesetCollisionPtr);
    for (int c = 0; m_source.rom(bank, list + c) != 0xff; c++){
        if (m_source.rom(bank, list + c) == tile){
            return true;
        }
    }
    return false;
}
//  Yellow: it is always where the player was a step ago.
bool Game::pikachu_is_there(Spot place) const{
    const Spot its = person_at(15);
    return bit(wPikachuSpawnStateFlags, "BIT_PIKACHU_SPAWN_STARTER") && !ram(wWalkBikeSurfState) && its.x == place.x && its.y == place.y;
}
void Game::pikachu_follows(bool on){
    set_bit(wPikachuSpawnStateFlags, "BIT_PIKACHU_SPAWN_STARTER", on);
    put_person(15, here().x, here().y + 1);
}
//  Two tiles that nobody goes between: another height.
bool Game::pair_collision(const char* table, int from, int to){
    const Label pairs = m_source.label(table);
    for (int c = 0; m_source.rom(pairs, c) != 0xff; c += 3){
        const int one = m_source.rom(pairs, c + 1);
        const int two = m_source.rom(pairs, c + 2);
        if (m_source.rom(pairs, c) == ram(wCurMapTileset) && ((one == from && two == to) || (two == from && one == to))){
            return true;
        }
    }
    return false;
}
bool Game::controlled() const{
    return ram(wNPCMovementScriptPointerTableNum) || bit(wMovementFlags, "BIT_EXITING_DOOR") ||
        bit(wStatusFlags5, "BIT_SCRIPTED_MOVEMENT_STATE");
}
void Game::set_player_facing(int facing_now){
    ram(wSpriteStateData1 + 9) = (uint8_t)facing_now;
    ram(wPlayerDirection) = (uint8_t)(
        facing_now == FACE_DOWN ? WAY_DOWN : facing_now == FACE_UP ? WAY_UP : facing_now == FACE_LEFT ? WAY_LEFT : WAY_RIGHT
    );
    ram(wPlayerLastStopDirection) = ram(wPlayerDirection);
}


// ---------------------------------------------------------------------------
//  A map is loaded
// ---------------------------------------------------------------------------

//  Who of this map can be there or not. A town is known from now on.
void Game::load_toggle_list(){
    const int map = ram(wCurMap);
    if (map < c("FIRST_ROUTE_MAP")){
        ram(wTownVisitedFlag + map / 8) |= (uint8_t)(1 << (map % 8));
    }
    const Label pointers = m_source.label("ToggleableObjectMapPointers");
    const Label states = m_source.label("ToggleableObjectStates");
    int from = m_source.rom16(pointers, map * 2);
    int flag = (from - states.address) / 3;
    int at = wToggleableObjectList;
    for (; m_source.rom(states.bank, from) == map; from += 3, flag++){
        ram(at++) = m_source.rom(states.bank, from + 1);
        ram(at++) = (uint8_t)flag;
    }
    ram(at) = 0xff;
}

void Game::load_map_header(){
    load_toggle_list();
    const int map = ram(wCurMap);
    ram(hLoadedROMBank) = m_source.rom(m_source.label("MapHeaderBanks"), map);
    const int bank = ram(hLoadedROMBank);
    const bool saved = (ram(wCurMapTileset) & 0x80) != 0;
    ram(wCurMapTileset) &= 0x7f;
    ram(hPreviousTileset) = ram(wCurMapTileset);
    if (!saved){
        int from = m_source.rom16(m_source.label("MapHeaderPointers"), map * 2);
        for (int c = 0; c < 10; c++){
            ram(wCurMapHeader + c) = m_source.rom(bank, from++);
        }
        const int sides[4] = {wNorthConnectionHeader, wSouthConnectionHeader, wWestConnectionHeader, wEastConnectionHeader};
        for (int side = 0; side < 4; side++){
            ram(sides[side]) = 0xff;
            if (ram(wCurMapConnections) & (8 >> side)){
                for (int c = 0; c < 11; c++){
                    ram(sides[side] + c) = m_source.rom(bank, from++);
                }
            }
        }
        const int objects = m_source.rom16(bank, from);
        set_little(wObjectDataPointerTemp, objects);
        load_map_people();
    }
    //  The tileset
    const Label tileset = m_source.label("Tilesets");
    for (int c = 0; c < 11; c++){
        ram(wTilesetBank + c) = m_source.rom(tileset, ram(wCurMapTileset) * 12 + c);
    }
    if (!saved && ram(wDestinationWarpID) != 0xff){
        const int warp = wWarpEntries + ram(wDestinationWarpID) * 4;
        ram(wYCoord) = ram(warp);
        ram(wXCoord) = ram(warp + 1);
    }
    //  Its wild Pokemon
    const Label wild = m_source.label("WildDataPointers");
    int data = m_source.rom16(wild, map * 2);
    for (const int area : {wGrassRate, wWaterRate}){
        ram(area) = m_source.rom(wild.bank, data++);
        if (ram(area)){
            for (int c = 0; c < 20; c++){
                ram(area + 1 + c) = m_source.rom(wild.bank, data++);
            }
        }
    }
    ram(wCurrentMapHeight2) = (uint8_t)(ram(wCurMapHeight) * 2);
    ram(wCurrentMapWidth2) = (uint8_t)(ram(wCurMapWidth) * 2);
}

//  Warps, signs, people.
void Game::load_map_people(){
    const int bank = ram(hLoadedROMBank);
    int from = little(wObjectDataPointerTemp);
    ram(wMapBackgroundTile) = m_source.rom(bank, from++);
    const int warps = m_source.rom(bank, from++);
    ram(wNumberOfWarps) = (uint8_t)warps;
    for (int c = 0; c < warps * 4; c++){
        ram(wWarpEntries + c) = m_source.rom(bank, from++);
    }
    const int signs = m_source.rom(bank, from++);
    ram(wNumSigns) = (uint8_t)signs;
    for (int c = 0; c < signs; c++){
        ram(wSignCoords + c * 2) = m_source.rom(bank, from++);
        ram(wSignCoords + c * 2 + 1) = m_source.rom(bank, from++);
        ram(wSignTextIDs + c) = m_source.rom(bank, from++);
    }
    if (bit(wStatusFlags4, "BIT_BATTLE_OVER_OR_BLACKOUT")){
        return;                             //  After a battle all stand where they stood.
    }
    const int people = m_source.rom(bank, from++);
    ram(wNumSprites) = (uint8_t)people;
    for (int c = 0; c < 0xf0; c++){
        ram(wSpriteStateData1 + 0x10 + c) = 0;
        ram(wSpriteStateData2 + 0x10 + c) = 0;
    }
    for (int number = 1; number < 16; number++){
        ram(person_address(number, 2)) = 0xff;
    }
    for (int number = 1; number <= people; number++){
        ram(person_address(number, 0)) = m_source.rom(bank, from++);
        ram(person_address2(number, 4)) = m_source.rom(bank, from++);
        ram(person_address2(number, 5)) = m_source.rom(bank, from++);
        ram(person_address2(number, 6)) = m_source.rom(bank, from++);
        const int entry = (number - 1) * 2;
        ram(wMapSpriteData + entry) = m_source.rom(bank, from++);
        const uint8_t text = m_source.rom(bank, from++);
        ram(wMapSpriteData + entry + 1) = (uint8_t)(text & 0x3f);
        ram(wMapSpriteExtraData + entry) = 0;
        ram(wMapSpriteExtraData + entry + 1) = 0;
        if (text & 0x40){
            ram(wMapSpriteExtraData + entry) = m_source.rom(bank, from++);
            ram(wMapSpriteExtraData + entry + 1) = m_source.rom(bank, from++);
        }else if (text & 0x80){
            ram(wMapSpriteExtraData + entry) = m_source.rom(bank, from++);
        }
        //  Where somebody looks who only stands.
        const uint8_t way = ram(wMapSpriteData + entry);
        ram(person_address(number, 9)) = (uint8_t)(
            way == 0xd1 ? FACE_UP : way == 0xd2 ? FACE_LEFT : way == 0xd3 ? FACE_RIGHT : FACE_DOWN
        );
    }
}

void Game::load_block_map(){
    const int width = ram(wCurMapWidth);
    const int height = ram(wCurMapHeight);
    const int stride = width + 6;
    for (int at = wOverworldMap; at < wOverworldMapEnd; at++){
        ram(at) = ram(wMapBackgroundTile);
    }
    const int bank = ram(hLoadedROMBank);
    const int from = little(wCurMapDataPtr);
    for (int y = 0; y < height; y++){
        for (int x = 0; x < width; x++){
            ram(wOverworldMap + (y + 3) * stride + x + 3) = m_source.rom(bank, from + y * width + x);
        }
    }
    //  Three blocks of what lies next to it.
    const int sides[4] = {wNorthConnectionHeader, wSouthConnectionHeader, wWestConnectionHeader, wEastConnectionHeader};
    for (int side = 0; side < 4; side++){
        const int at = sides[side];
        if (ram(at) == 0xff){
            continue;
        }
        const int other_bank = m_source.rom(m_source.label("MapHeaderBanks"), ram(at));
        const int strip = little(at + 1);
        const int to = little(at + 3);
        const int length = ram(at + 5);
        const int other_width = ram(at + 6);
        const int rows = side < 2 ? 3 : length;
        const int columns = side < 2 ? length : 3;
        for (int y = 0; y < rows; y++){
            for (int x = 0; x < columns; x++){
                ram(to + y * stride + x) = m_source.rom(other_bank, strip + y * other_width + x);
            }
        }
    }
}

void Game::enter_map(){
    ram(wJoyIgnore) = 0xff;
    ram(wWalkCounter) = 0;
    ram(wLetterPrintingDelayFlags) = 1;
    ram(hWY) = 0x90;
    load_map_header();
    load_block_map();
    put_view_pointer();
    delay(4);
    //  ClearVariablesOnEnterMap
    ram(wStepCounter) = 0;
    ram(wIsInBattle) = 0;
    ram(hJoyPressed) = 0;
    ram(hJoyHeld) = 0;
    ram(wActionResultOrTookBattleTurn) = 0;
    ram(wUnusedMapVariable) = 0;
    ram(wCardKeyDoorY) = 0;
    ram(wCardKeyDoorX) = 0;
    if (bit(wStatusFlags2, "BIT_WILD_ENCOUNTER_COOLDOWN")){
        ram(wNumberOfNoRandomBattleStepsLeft) = 3;
    }
    const bool after_battle = bit(wStatusFlags4, "BIT_BATTLE_OVER_OR_BLACKOUT");
    set_bit(wStatusFlags4, "BIT_BATTLE_OVER_OR_BLACKOUT", false);
    if (after_battle){
        //  Who stands in the way out can still go.
        for (int at = wWarpEntries; at < wWarpEntries + ram(wNumberOfWarps) * 4; at += 4){
            if (ram(at) == ram(wYCoord) && ram(at + 1) == ram(wXCoord)){
                set_bit(wMovementFlags, "BIT_STANDING_ON_WARP");
            }
        }
        delay(24);
    }else{
        set_bit(wStatusFlags1, "BIT_STRENGTH_ACTIVE", false);
    }
    if (bit(wStatusFlags6, "BIT_FLY_WARP") || bit(wStatusFlags6, "BIT_DUNGEON_WARP")){
        set_bit(wStatusFlags6, "BIT_FLY_WARP", false);
        set_bit(wStatusFlags6, "BIT_DUNGEON_WARP", false);
        delay(90);
    }
    //  Cycling Road, and the currents of the Seafoam Islands.
    if (!bit(wStatusFlags6, "BIT_ALWAYS_ON_BIKE")){
        const Label places = m_source.label("ForcedBikeOrSurfMaps");
        for (int at = 0; m_source.rom(places, at) != 0xff; at += 3){
            if (m_source.rom(places, at) == ram(wCurMap) &&
                m_source.rom(places, at + 1) == ram(wYCoord) && m_source.rom(places, at + 2) == ram(wXCoord)
            ){
                if (on_map("SEAFOAM_ISLANDS_B3F")){
                    ram(wSeafoamIslandsB3FCurScript) = (uint8_t)c("SCRIPT_SEAFOAMISLANDSB3F_MOVE_OBJECT");
                    ram(wWalkBikeSurfState) = 2;
                }else if (on_map("SEAFOAM_ISLANDS_B4F")){
                    ram(wSeafoamIslandsB4FCurScript) = (uint8_t)c("SCRIPT_SEAFOAMISLANDSB4F_MOVE_OBJECT");
                    ram(wWalkBikeSurfState) = 2;
                }else{
                    set_bit(wStatusFlags6, "BIT_ALWAYS_ON_BIKE");
                    ram(wWalkBikeSurfState) = 1;
                }
                break;
            }
        }
    }
    //  No bicycle indoors.
    if (ram(wWalkBikeSurfState) == 1 && !on_map("ROUTE_23") && !on_map("INDIGO_PLATEAU")){
        const Label tilesets = m_source.label("BikeRidingTilesets");
        bool allowed = false;
        for (int at = 0; m_source.rom(tilesets, at) != 0xff; at++){
            allowed |= m_source.rom(tilesets, at) == ram(wCurMapTileset);
        }
        if (!allowed){
            ram(wWalkBikeSurfState) = 0;
        }
    }
    set_bit(wStatusFlags3, "BIT_NO_NPC_FACE_PLAYER", false);
    update_people();
    set_bit(wCurrentMapScriptFlags, "BIT_CUR_MAP_LOADED_1");
    set_bit(wCurrentMapScriptFlags, "BIT_CUR_MAP_LOADED_2");
    ram(wJoyIgnore) = 0;
    if (!after_battle){
        note("Map " + m_map_names[ram(wCurMap)] + " (" + std::to_string(ram(wXCoord)) + ", " + std::to_string(ram(wYCoord)) + ")");
    }
}

//  Where FLY, a hole, an ESCAPE ROPE or a blackout leads: wCurMap is set.
void Game::special_warp(){
    const int map = ram(wCurMap);
    const Label places = m_source.label("FlyWarpDataPtr");
    for (int c = 0; c < 13; c++){
        if (m_source.rom(places, c * 4) == map){
            const int data = m_source.rom16(places, c * 4 + 2);
            ram(wYCoord) = m_source.rom(places.bank, data + 2);
            ram(wXCoord) = m_source.rom(places.bank, data + 3);
            break;
        }
    }
    ram(wDestinationWarpID) = 0xff;
    ram(wCurMapTileset) = 0;                        //  (Of the map before, and with the bit of a saved game.)
    if (outside_map(map)){
        ram(wLastMap) = (uint8_t)map;
    }
    ram(wWalkBikeSurfState) = 0;
    ram(wMapPalOffset) = 0;
    set_bit(wStatusFlags6, "BIT_ALWAYS_ON_BIKE", false);
    ram(wPlayerDirection) = WAY_DOWN;
    ram(wSpriteStateData1 + 9) = FACE_DOWN;
}

//  All have fainted: half of the money, and the last Pokemon Center.
void Game::black_out(){
    note("Blacked out");
    delay(60);
    set_bit(wStatusFlags4, "BIT_BATTLE_OVER_OR_BLACKOUT", false);
    ram(wStatusFlags5) = 0;
    ram(wStatusFlags7) = 0;
    ram(wSimulatedJoypadStatesIndex) = 0;
    ram(wNPCMovementScriptPointerTableNum) = 0;
    ram(wMovementFlags) = 0;
    ram(wMiscFlags) = 0;
    ram(wIsInBattle) = 0;
    ram(wCurOpponent) = 0;
    ram(wFontLoaded) = 0;
    ram(wSafariZoneGameOver) = 0;
    int have = 0;
    for (int b = 0; b < 3; b++){
        have = have * 100 + (ram(wPlayerMoney + b) >> 4) * 10 + (ram(wPlayerMoney + b) & 0x0f);
    }
    have /= 2;
    for (int b = 2; b >= 0; b--){
        ram(wPlayerMoney + b) = (uint8_t)((have / 10 % 10) << 4 | have % 10);
        have /= 100;
    }
    heal();
    ram(wCurMap) = ram(wLastBlackoutMap);
    special_warp();
    delay(20);
}


// ---------------------------------------------------------------------------
//  The loop
// ---------------------------------------------------------------------------

void Game::overworld(){
    for (;;){
        try{
            if (m_own.enter){
                m_own.enter = 0;
                enter_map();
            }
            for (;;){
                m_is_quiet = true;
                frame();
                m_is_quiet = false;
                pass();
            }
        }catch (const EnterMap&){
            m_own.enter = 1;
        }catch (const BlackedOut&){
            black_out();
            m_own.enter = 1;
        }
    }
}

//  What JoypadOverworld does: the script of the map, then the keys, which the
//  game may press itself.
void Game::joypad_overworld(){
    ram(wSpriteStateData1 + 3) = 0;
    ram(wSpriteStateData1 + 5) = 0;
    run_map_script();
    joypad();
    if (on_map("ROUTE_17") && !bit(wStatusFlags7, "BIT_TRAINER_BATTLE") &&
        !(ram(hJoyHeld) & (KEY_ARROWS | KEY_A | KEY_B))
    ){
        ram(hJoyHeld) = KEY_DOWN;
    }
    if (!bit(wStatusFlags5, "BIT_SCRIPTED_MOVEMENT_STATE")){
        return;
    }
    if (ram(hJoyHeld) & ram(wOverrideSimulatedJoypadStatesMask)){
        return;
    }
    uint8_t& index = ram(wSimulatedJoypadStatesIndex);
    index--;
    if (index != 0xff){
        ram(hJoyHeld) = ram(wSimulatedJoypadStatesEnd + index);
        if (!ram(hJoyHeld)){
            ram(hJoyPressed) = 0;
            ram(hJoyReleased) = 0;
        }
        return;
    }
    index = 0;
    ram(wUnusedOverrideSimulatedJoypadStatesIndex) = 0;
    ram(wSimulatedJoypadStatesEnd) = 0;
    ram(wJoyIgnore) = 0;
    ram(hJoyHeld) = 0;
    ram(wMovementFlags) &= 0xf8;            //  All but what lasts longer (a jump, spinning)
    set_bit(wStatusFlags5, "BIT_SCRIPTED_MOVEMENT_STATE", false);
}

void Game::run_map_script(){
    boulder_push();
    //  One step out of a door.
    if (bit(wMovementFlags, "BIT_STANDING_ON_DOOR")){
        set_bit(wMovementFlags, "BIT_STANDING_ON_DOOR", false);
        const Label doors = m_source.label("DoorTileIDPointers");
        const int standing = tile_in_map(ram(wXCoord), ram(wYCoord));
        for (int at = 0; m_source.rom(doors, at) != 0xff; at += 3){
            if (m_source.rom(doors, at) != ram(wCurMapTileset)){
                continue;
            }
            for (int list = m_source.rom16(doors, at + 1); m_source.rom(doors.bank, list); list++){
                if (m_source.rom(doors.bank, list) == standing){
                    ram(wJoyIgnore) = 0xfc;
                    set_bit(wMovementFlags, "BIT_EXITING_DOOR");
                    simulate("D");
                    m_script_walks = false;
                    return;
                }
            }
            break;
        }
    }
    m_no_trainers = false;
    //  A script that makes the player walk waits until he is there.
    if (m_script_walks && controlled()){
        return;
    }
    m_script_walks = false;
    const auto found = m_map_scripts.find(ram(wCurMap));
    if (found != m_map_scripts.end()){
        const uint8_t map = ram(wCurMap);
        found->second();
        if (m_no_trainers || ram(wCurMap) != map || controlled() || bit(wStatusFlags3, "BIT_WARP_FROM_CUR_SCRIPT")){
            return;
        }
    }
    const auto fighters = m_map_trainers.find(ram(wCurMap));
    if (fighters != m_map_trainers.end()){
        trainers(fighters->second.c_str());
    }
}

void Game::pass(){
    frame();
    if (bit(wMovementFlags, "BIT_LEDGE_OR_FISHING") && !ram(wWalkCounter) &&
        !bit(wStatusFlags5, "BIT_SCRIPTED_MOVEMENT_STATE")
    ){
        set_bit(wMovementFlags, "BIT_LEDGE_OR_FISHING", false);
        ram(wJoyIgnore) = 0;
    }
    if (ram(wWalkCounter)){
        update_people();
        advance_player();
        return;
    }
    joypad_overworld();
    safari_balls();
    if (ram(wSafariZoneGameOver)){
        take_warp(-1);
        return;
    }
    if (bit(wStatusFlags3, "BIT_WARP_FROM_CUR_SCRIPT")){
        set_bit(wStatusFlags3, "BIT_WARP_FROM_CUR_SCRIPT", false);
        take_warp(-1);
        return;
    }
    if (bit(wStatusFlags6, "BIT_FLY_WARP") || bit(wStatusFlags6, "BIT_DUNGEON_WARP")){
        //  A hole: where one lands is in a list of its own.
        update_people();
        delay(40);
        if (bit(wStatusFlags6, "BIT_DUNGEON_WARP")){
            const int map = ram(wDungeonWarpDestinationMap);
            const int which = ram(wWhichDungeonWarp);
            const Label list = m_source.label("DungeonWarpList");
            const Label data = m_source.label("DungeonWarpData");
            for (int c = 0; m_source.rom(list, c * 2) != 0xff; c++){
                if (m_source.rom(list, c * 2) == map && m_source.rom(list, c * 2 + 1) == which){
                    ram(wYCoord) = m_source.rom(data, c * 6 + 2);
                    ram(wXCoord) = m_source.rom(data, c * 6 + 3);
                    break;
                }
            }
            ram(wCurMap) = (uint8_t)map;
            ram(wDestinationWarpID) = 0xff;
            ram(wWalkBikeSurfState) = 0;
            set_bit(wStatusFlags3, "BIT_ON_DUNGEON_WARP", false);
            set_bit(wStatusFlags6, "BIT_DUNGEON_WARP", false);
        }
        throw EnterMap();
    }
    const uint8_t keys = bit(wStatusFlags5, "BIT_SCRIPTED_MOVEMENT_STATE") ? ram(hJoyHeld) : ram(hJoyPressed);
    if (keys & KEY_START){
        display_text(0);
        return;
    }
    if (keys & KEY_A){
        if (bit(wStatusFlags5, "BIT_UNKNOWN_5_2")){
            return;
        }
        if (controlled()){
            return;
        }
        press_a();
        return;
    }
    const uint8_t held = ram(hJoyHeld);
    if (!(held & KEY_ARROWS)){
        set_bit(wMiscFlags, "BIT_TURNING", false);
        ram(wPikachuCollisionCounter) = 0;
        update_people();
        ram(wCheckFor180DegreeTurn) = 1;
        if (ram(wPlayerMovingDirection)){
            ram(wPlayerLastStopDirection) = ram(wPlayerMovingDirection);
            ram(wPlayerMovingDirection) = 0;
        }
        return;
    }
    const int way = held & KEY_DOWN ? WAY_DOWN : held & KEY_UP ? WAY_UP : held & KEY_LEFT ? WAY_LEFT : WAY_RIGHT;
    ram(wSpriteStateData1 + 3) = (uint8_t)(way == WAY_DOWN ? 1 : way == WAY_UP ? -1 : 0);
    ram(wSpriteStateData1 + 5) = (uint8_t)(way == WAY_RIGHT ? 1 : way == WAY_LEFT ? -1 : 0);
    ram(wPlayerDirection) = (uint8_t)way;
    if (!bit(wStatusFlags5, "BIT_SCRIPTED_MOVEMENT_STATE") && ram(wCheckFor180DegreeTurn) &&
        ram(wPlayerLastStopDirection) != way
    ){
        //  Turns first. That can already bring a wild Pokemon.
        set_bit(wMiscFlags, "BIT_TURNING");
        ram(wPikachuCollisionCounter) = 8;
        ram(wCheckFor180DegreeTurn) = 0;
        ram(wPlayerMovingDirection) = (uint8_t)way;
        new_battle();
        return;
    }
    ram(wPlayerMovingDirection) = (uint8_t)way;
    update_people();
    if (ram(wWalkBikeSurfState) == 2){
        if (collision_on_water()){
            return;
        }
    }else if (collision_on_land()){
        if (bit(wMovementFlags, "BIT_STANDING_ON_WARP") && extra_warp_check()){
            warps_after_collision();
        }
        return;
    }
    ram(wWalkCounter) = 8;
    advance_player();
}

void Game::advance_player(){
    set_bit(wMiscFlags, "BIT_TURNING", false);
    int times = 1;
    if (ram(wWalkBikeSurfState) == 1 && !bit(wMovementFlags, "BIT_LEDGE_OR_FISHING") &&
        !ram(wNPCMovementScriptPointerTableNum) &&
        !(on_map("ROUTE_17") && (ram(hJoyHeld) & (KEY_UP | KEY_LEFT | KEY_RIGHT)))
    ){
        times = 2;                          //  The bicycle
    }
    ram(wWalkCounter) = (uint8_t)(ram(wWalkCounter) - times);
    if (ram(wWalkCounter)){
        return;
    }
    if (yellow()){
        put_person(15, here().x, here().y);
    }
    ram(wYCoord) = (uint8_t)(ram(wYCoord) + ram(wSpriteStateData1 + 3));
    ram(wXCoord) = (uint8_t)(ram(wXCoord) + ram(wSpriteStateData1 + 5));
    put_view_pointer();
    step_ends();
}

void Game::step_ends(){
    if (!bit(wStatusFlags5, "BIT_SCRIPTED_MOVEMENT_STATE")){
        ram(wStepCounter)--;
        if (yellow() && ram(wStepCounter) == 0 && (random() & 1)){
            pikachu_feels("PIKAHAPPY_WALKING");
        }
        if (bit(wStatusFlags2, "BIT_WILD_ENCOUNTER_COOLDOWN") && --ram(wNumberOfNoRandomBattleStepsLeft) == 0){
            set_bit(wStatusFlags2, "BIT_WILD_ENCOUNTER_COOLDOWN", false);
        }
    }
    if (event("EVENT_IN_SAFARI_ZONE")){
        safari_steps();
        if (ram(wSafariZoneGameOver)){
            take_warp(-1);
            return;
        }
    }
    if (poison_step()){
        throw BlackedOut();
    }
    //  (Before it: the map is loaded again after a battle, and sets it.)
    set_bit(wMovementFlags, "BIT_STANDING_ON_WARP", false);
    if (!new_battle()){
        warps_after_step();
    }
}

//  True: all have fainted.
bool Game::poison_step(){
    if (bit(wStatusFlags5, "BIT_SCRIPTED_MOVEMENT_STATE") || !ram(wPartyCount) || (ram(wStepCounter) & 3)){
        return false;
    }
    bool ill = false;
    for (int c = 0; c < ram(wPartyCount); c++){
        const int at = member(c);
        const int hp = big(at + 1);
        if (!(ram(at + 4) & 8) || hp == 0){
            continue;
        }
        ill = true;
        set_big(at + 1, hp - 1);
        if (hp == 1){
            ram(at + 4) = 0;
            for (int l = 0; l < 11; l++){
                ram(wNameBuffer + l) = ram(wPartyMonNicks + c * 11 + l);
            }
            say("_PokemonFaintedText");
            pikachu_feels("PIKAHAPPY_PSNFNT", c);
        }
    }
    if (ill){
        delay(4);
    }
    if (any_alive()){
        return false;
    }
    say("_PlayerBlackedOutText");
    return true;
}

bool Game::new_battle(){
    if (bit(wStatusFlags3, "BIT_ON_DUNGEON_WARP") || controlled() || bit(wStatusFlags4, "BIT_NO_BATTLES")){
        return false;
    }
    if (!wild_encounter()){
        return false;
    }
    battle(false);
    battle_occurred();
    return true;
}
//  The map is loaded again; who stands on it stays where it is.
void Game::battle_occurred(){
    set_bit(wStatusFlags3, "BIT_TALKED_TO_TRAINER", false);
    set_bit(wStatusFlags7, "BIT_TRAINER_BATTLE", false);
    ram(hJoyHeld) = 0;
    ram(wCurOpponent) = 0;
    if (on_map("CINNABAR_GYM")){
        set("EVENT_2A7");
    }
    set_bit(wStatusFlags4, "BIT_BATTLE_OVER_OR_BLACKOUT");
    if (!on_map("OAKS_LAB") && !any_alive()){
        ram(wIsInBattle) = 0xff;
        throw BlackedOut();
    }
    delay(10);
    ram(wDestinationWarpID) = 0xff;
    enter_map();
}


// ---------------------------------------------------------------------------
//  What stops a step
// ---------------------------------------------------------------------------

bool Game::handle_ledge(){
    if (ram(wCurMapTileset) != 0){
        return false;
    }
    const Spot ahead = in_front();
    const int standing = tile_in_map(ram(wXCoord), ram(wYCoord));
    const int next = tile_in_map(ahead.x, ahead.y);
    const Label ledges = m_source.label("LedgeTiles");
    for (int at = 0; m_source.rom(ledges, at) != 0xff; at += 4){
        if (m_source.rom(ledges, at) == facing() && m_source.rom(ledges, at + 1) == standing &&
            m_source.rom(ledges, at + 2) == next && (m_source.rom(ledges, at + 3) & ram(hJoyHeld))
        ){
            const char* const way = facing() == FACE_DOWN ? "DD" : facing() == FACE_LEFT ? "LL" : "RR";
            ram(wJoyIgnore) = 0xff;
            set_bit(wMovementFlags, "BIT_LEDGE_OR_FISHING");
            simulate(way);
            return true;
        }
    }
    return false;
}
bool Game::collision_on_land(){
    if (bit(wMovementFlags, "BIT_LEDGE_OR_FISHING") || ram(wSimulatedJoypadStatesIndex)){
        return false;
    }
    const Spot ahead = in_front();
    if (yellow() && pikachu_is_there(ahead) && !(ram(hJoyHeld) & KEY_B)){
        //  It goes out of the way after a moment.
        uint8_t& count = ram(wPikachuCollisionCounter);
        if (count && --count){
            return true;
        }
    }
    for (int number = 1; number <= ram(wNumSprites); number++){
        if (ram(person_address(number, 2)) == 0xff){
            continue;
        }
        const Spot there = person_at(number);
        if (there.x == ahead.x && there.y == ahead.y){
            return true;
        }
        //  Somebody who is just leaving that place.
        if (ram(person_address(number, 1)) == 3 && ram(person_address2(number, 0)) > 8 &&
            there.x - (int8_t)ram(person_address(number, 5)) == ahead.x &&
            there.y - (int8_t)ram(person_address(number, 3)) == ahead.y
        ){
            return true;
        }
    }
    const int next = tile_in_map(ahead.x, ahead.y);
    ram(wTileInFrontOfPlayer) = (uint8_t)next;
    if (handle_ledge()){
        return true;                        //  The jump begins with the next pass.
    }
    return pair_collision("TilePairCollisionsLand", tile_in_map(ram(wXCoord), ram(wYCoord)), next) || !passable(next);
}
bool Game::collision_on_water(){
    if (bit(wStatusFlags5, "BIT_SCRIPTED_MOVEMENT_STATE")){
        return false;
    }
    const Spot ahead = in_front();
    const int next = tile_in_map(ahead.x, ahead.y);
    ram(wTileInFrontOfPlayer) = (uint8_t)next;
    bool person = false;
    for (int number = 1; number <= ram(wNumSprites); number++){
        const Spot there = person_at(number);
        person |= ram(person_address(number, 2)) != 0xff && there.x == ahead.x && there.y == ahead.y;
    }
    if (!person){
        if (pair_collision("TilePairCollisionsWater", tile_in_map(ram(wXCoord), ram(wYCoord)), next)){
            return true;
        }
        if (next == 0x14 || next == 0x48 || (next == 0x32 && ram(wCurMapTileset) != c("SHIP_PORT"))){
            return false;
        }
    }else{
        return true;
    }
    if (next != 0x32 && !passable(next)){
        return true;
    }
    ram(wWalkBikeSurfState) = 0;
    return false;
}


// ---------------------------------------------------------------------------
//  Doors
// ---------------------------------------------------------------------------

bool Game::on_door_or_warp_tile(){
    const int standing = tile_in_map(ram(wXCoord), ram(wYCoord));
    const Label doors = m_source.label("DoorTileIDPointers");
    for (int at = 0; m_source.rom(doors, at) != 0xff; at += 3){
        if (m_source.rom(doors, at) == ram(wCurMapTileset)){
            for (int list = m_source.rom16(doors, at + 1); m_source.rom(doors.bank, list); list++){
                if (m_source.rom(doors.bank, list) == standing){
                    return true;
                }
            }
        }
    }
    const Label tiles_of = m_source.label("WarpTileIDPointers");
    for (int list = m_source.rom16(tiles_of, ram(wCurMapTileset) * 2); m_source.rom(tiles_of.bank, list) != 0xff; list++){
        if (m_source.rom(tiles_of.bank, list) == standing){
            set_bit(wMovementFlags, "BIT_STANDING_ON_WARP", false);
            return true;
        }
    }
    return false;
}
bool Game::extra_warp_check(){
    const int map = ram(wCurMap);
    const int tileset = ram(wCurMapTileset);
    const bool second = map != c("SS_ANNE_3F") && (
        map == c("ROCKET_HIDEOUT_B1F") || map == c("ROCKET_HIDEOUT_B2F") || map == c("ROCKET_HIDEOUT_B4F") ||
        map == c("ROCK_TUNNEL_1F") || tileset == c("OVERWORLD") || tileset == c("SHIP") ||
        tileset == c("SHIP_PORT") || tileset == c("PLATEAU")
    );
    if (!second){
        switch (facing()){
        case FACE_DOWN: return ram(wYCoord) == ram(wCurrentMapHeight2) - 1;
        case FACE_UP: return ram(wYCoord) == 0;
        case FACE_LEFT: return ram(wXCoord) == 0;
        default: return ram(wXCoord) == ram(wCurrentMapWidth2) - 1;
        }
    }
    const Spot ahead = in_front();
    const int next = tile_in_map(ahead.x, ahead.y);
    if (map == c("SS_ANNE_BOW")){
        return next == 0x15;
    }
    const Label lists = m_source.label("WarpTileListPointers");
    for (int list = m_source.rom16(lists, facing() / 2); m_source.rom(lists.bank, list) != 0xff; list++){
        if (m_source.rom(lists.bank, list) == next){
            return true;
        }
    }
    return false;
}

void Game::warps_after_step(){
    for (int number = 0; number < ram(wNumberOfWarps); number++){
        const int at = wWarpEntries + number * 4;
        if (ram(at) != ram(wYCoord) || ram(at + 1) != ram(wXCoord)){
            continue;
        }
        set_bit(wMovementFlags, "BIT_STANDING_ON_WARP");
        if (!on_door_or_warp_tile()){
            if (!extra_warp_check()){
                continue;
            }
            if (!bit(wStatusFlags7, "BIT_FORCED_WARP")){
                joypad();
                if (!(ram(hJoyHeld) & KEY_ARROWS)){
                    continue;
                }
            }
        }
        take_warp(number);
        return;
    }
    map_connections();
}
bool Game::warps_after_collision(){
    for (int number = 0; number < ram(wNumberOfWarps); number++){
        const int at = wWarpEntries + number * 4;
        if (ram(at) == ram(wYCoord) && ram(at + 1) == ram(wXCoord)){
            take_warp(number);
            return true;
        }
    }
    return false;
}

//  Through the door "number", or (-1) to the place that a script has named.
void Game::take_warp(int number){
    if (number >= 0){
        const int at = wWarpEntries + number * 4;
        ram(wDestinationWarpID) = ram(at + 2);
        ram(hWarpDestinationMap) = ram(at + 3);
        ram(wWarpedFromWhichWarp) = (uint8_t)number;
    }
    ram(wWarpedFromWhichMap) = ram(wCurMap);
    const int tileset = ram(wCurMapTileset);
    if (tileset == c("OVERWORLD") || tileset == c("PLATEAU")){
        ram(wLastMap) = ram(wCurMap);
        ram(wCurMap) = ram(hWarpDestinationMap);
        if (on_map("ROCK_TUNNEL_1F")){
            ram(wMapPalOffset) = 6;
            delay(16);
        }
        delay(16);
    }else if (ram(hWarpDestinationMap) != 0xff){
        //  A pad that takes somebody away shows him whirling.
        const Label pads = m_source.label("WarpPadAndHoleData");
        const int standing = tile_in_map(ram(wXCoord), ram(wYCoord));
        bool pad = false;
        for (int at = 0; m_source.rom(pads, at) != 0xff; at += 3){
            pad |= m_source.rom(pads, at) == tileset && m_source.rom(pads, at + 1) == standing && m_source.rom(pads, at + 2) == 1;
        }
        ram(wCurMap) = ram(hWarpDestinationMap);
        if (pad){
            set_bit(wStatusFlags6, "BIT_FLY_WARP");
            delay(80);
        }else{
            delay(16);
        }
        set_bit(wMovementFlags, "BIT_STANDING_ON_DOOR", false);
        set_bit(wMovementFlags, "BIT_EXITING_DOOR", false);
    }else{
        ram(wCurMap) = ram(wLastMap);
        ram(wMapPalOffset) = 0;
        delay(16);
    }
    set_bit(wMovementFlags, "BIT_STANDING_ON_DOOR");
    //  Half a second without buttons.
    ram(wIgnoreInputCounter) = 30;
    set_bit(wStatusFlags5, "BIT_DISABLE_JOYPAD");
    set_bit(wStatusFlags5, "BIT_UNKNOWN_5_2");
    set_bit(wStatusFlags5, "BIT_UNKNOWN_5_1");
    throw EnterMap();
}

//  Over the edge into the next map.
void Game::map_connections(){
    const int x = ram(wXCoord);
    const int y = ram(wYCoord);
    int at = 0;
    if (x == 0xff){
        at = wWestConnectionHeader;
    }else if (x == ram(wCurrentMapWidth2)){
        at = wEastConnectionHeader;
    }else if (y == 0xff){
        at = wNorthConnectionHeader;
    }else if (y == ram(wCurrentMapHeight2)){
        at = wSouthConnectionHeader;
    }else{
        return;
    }
    const bool aside = at == wWestConnectionHeader || at == wEastConnectionHeader;
    ram(wCurMap) = ram(at);
    const int new_y = ram(at + 7);
    const int new_x = ram(at + 8);
    ram(wYCoord) = (uint8_t)(aside ? y + new_y : new_y);
    ram(wXCoord) = (uint8_t)(aside ? new_x : x + new_x);
    ram(wDestinationWarpID) = 0xff;
    load_map_header();
    load_block_map();
    put_view_pointer();
    update_people();
    note("Map " + m_map_names[ram(wCurMap)] + " (" + std::to_string(ram(wXCoord)) + ", " + std::to_string(ram(wYCoord)) + ")");
}


// ---------------------------------------------------------------------------
//  The people
// ---------------------------------------------------------------------------

void Game::update_people(){
    //  The player looks where he goes.
    if (!ram(wWalkCounter) && ram(wPlayerMovingDirection) && !(ram(wFontLoaded) & 1)){
        ram(wSpriteStateData1 + 9) = (uint8_t)facing_of(ram(wPlayerMovingDirection));
    }
    ram(wSpriteStateData1 + 2) = ram(wSpriteStateData1 + 9);
    for (int number = 1; number <= ram(wNumSprites); number++){
        update_person(number);
    }
}

bool Game::person_may_step(int number, int dx, int dy){
    const Spot from = person_at(number);
    const Spot to{from.x + dx, from.y + dy};
    if (to.x < 0 || to.y < 0 || to.x >= ram(wCurrentMapWidth2) || to.y >= ram(wCurrentMapHeight2) ||
        !passable(tile_in_map(to.x, to.y))
    ){
        return false;
    }
    //  Not off the screen, not onto somebody.
    if (abs(to.x - ram(wXCoord)) > 4 || abs(to.y - ram(wYCoord)) > 4 || on(to.x, to.y)){
        return false;
    }
    for (int other = 1; other <= ram(wNumSprites); other++){
        const Spot there = person_at(other);
        if (other != number && ram(person_address(other, 2)) != 0xff && there.x == to.x && there.y == to.y){
            return false;
        }
    }
    uint8_t& down = ram(person_address2(number, 2));
    uint8_t& right = ram(person_address2(number, 3));
    const int new_down = down + dy;
    const int new_right = right + dx;
    if ((dy >= 0 && new_down < 5) || new_down < 0 || new_right < 0){
        return false;
    }
    down = (uint8_t)new_down;
    right = (uint8_t)new_right;
    return true;
}

void Game::update_person(int number){
    uint8_t* const one = m_ram.data() + person_address(number, 0);
    uint8_t* const two = m_ram.data() + person_address2(number, 0);
    if (one[1] == 0){
        one[1] = 1;
        one[2] = 0xff;
        two[2] = 8;
        two[3] = 8;
        return;
    }
    const bool moved_by_script = two[6] < WALK;
    bool seen = !person_hidden(number);
    if (seen && !moved_by_script){
        const int x = two[5] - ram(wXCoord);
        const int y = two[4] - ram(wYCoord);
        seen = x >= 0 && x <= 9 && y >= 0 && y <= 8;
    }
    if (!seen){
        one[2] = 0xff;
        return;
    }
    one[2] = (uint8_t)(one[9] + ((number & 7) << 4));
    if (one[1] & 0x80){
        one[1] &= 0x7f;
        if (!bit(wStatusFlags3, "BIT_NO_NPC_FACE_PLAYER")){
            const int look = facing();
            one[9] = (uint8_t)(look == FACE_DOWN ? FACE_UP : look == FACE_UP ? FACE_DOWN : look == FACE_LEFT ? FACE_RIGHT : FACE_LEFT);
        }
        return;
    }
    if (ram(wFontLoaded) & 1){
        return;
    }
    switch (one[1]){
    case 2:
        if (moved_by_script || --two[8] == 0){
            one[1] = 1;
        }
        return;
    case 3:
        if (--two[0]){
            return;
        }
        one[3] = 0;
        one[5] = 0;
        if (moved_by_script){
            one[1] = 1;
        }else{
            two[8] = (uint8_t)(random() & 0x7f);
            one[1] = 2;
        }
        return;
    default:
        break;
    }
    if (ram(wWalkCounter) || moved_by_script){
        return;
    }
    const uint8_t way = ram(wMapSpriteData + (number - 1) * 2);
    if (two[6] == STAY && way == BOULDER){
        return;
    }
    //  0 to 3: down, up, left, right
    int turn = random() >> 6;
    switch (way){
    case 0xd0: turn = 0; break;
    case 0xd1: turn = 1; break;
    case 0xd2: turn = 2; break;
    case 0xd3: turn = 3; break;
    case 1: turn = turn & 1; break;
    case 2: turn = 2 + (turn & 1); break;
    default: break;
    }
    one[9] = (uint8_t)(turn * 4);
    const int dx = turn == 2 ? -1 : turn == 3 ? 1 : 0;
    const int dy = turn == 0 ? 1 : turn == 1 ? -1 : 0;
    if (two[6] == STAY || !person_may_step(number, dx, dy)){
        one[1] = 2;
        one[3] = 0;
        one[5] = 0;
        two[8] = (uint8_t)(random() & 0x7f);
        return;
    }
    two[4] = (uint8_t)(two[4] + dy);
    two[5] = (uint8_t)(two[5] + dx);
    one[3] = (uint8_t)dy;
    one[5] = (uint8_t)dx;
    two[0] = 16;
    one[1] = 3;
}


// ---------------------------------------------------------------------------
//  A button in front of something
// ---------------------------------------------------------------------------

//  The text of the sign or the person in front; 0: nothing.
int Game::text_in_front(bool with_signs){
    const Spot ahead = in_front();
    if (with_signs){
        for (int c = 0; c < ram(wNumSigns); c++){
            if (ram(wSignCoords + c * 2) == ahead.y && ram(wSignCoords + c * 2 + 1) == ahead.x){
                return ram(wSignTextIDs + c);
            }
        }
    }
    Spot far_place = ahead;
    if (with_signs){
        const int next = tile_in_map(ahead.x, ahead.y);
        for (int c = 0; c < 3; c++){
            if (ram(wTilesetTalkingOverTiles + c) == next){
                far_place = in_front(2);    //  Over a counter
                break;
            }
        }
    }
    for (int number = 1; number <= ram(wNumSprites); number++){
        if (ram(person_address(number, 2)) == 0xff || (ram(person_address(number, 1)) & 0x7f) == 3){
            continue;
        }
        const Spot there = person_at(number);
        if (there.x == far_place.x && there.y == far_place.y){
            ram(person_address(number, 1)) |= 0x80;
            return number;
        }
    }
    return 0;
}

//  Of the list of hidden things, then of the shelves; true: there was one.
bool Game::hidden_event(){
    const Spot ahead = in_front();
    const Label maps = m_source.label("HiddenEventMaps");
    int list = 0;
    if (m_source.yellow()){
        for (int at = 0; m_source.rom(maps, at) != 0xff; at += 3){
            if (m_source.rom(maps, at) == ram(wCurMap)){
                list = m_source.rom16(maps, at + 1);
                break;
            }
        }
    }else{
        for (int at = 0; m_source.rom(maps, at) != 0xff; at++){
            if (m_source.rom(maps, at) == ram(wCurMap)){
                list = m_source.rom16(m_source.label("HiddenEventPointers"), at * 2);
                break;
            }
        }
    }
    ram(wHiddenEventIndex) = 0;
    for (; list && m_source.rom(maps.bank, list) != 0xff; list += 6){
        if (m_source.rom(maps.bank, list) == ahead.y && m_source.rom(maps.bank, list + 1) == ahead.x){
            ram(wHiddenEventY) = (uint8_t)ahead.y;
            ram(wHiddenEventX) = (uint8_t)ahead.x;
            ram(wHiddenEventFunctionArgument) = m_source.rom(maps.bank, list + 2);
            const std::string& name = m_source.name_at(m_source.rom(maps.bank, list + 3), m_source.rom16(maps.bank, list + 4));
            const auto found = m_hidden.find(name);
            if (found != m_hidden.end()){
                found->second();
            }else{
                note("Nothing for the hidden place " + name);
            }
            return true;
        }
        ram(wHiddenEventIndex)++;
    }
    if (facing() == FACE_UP){
        const int next = tile_in_map(ahead.x, ahead.y);
        const Label shelves = m_source.label("BookshelfTileIDs");
        for (int at = 0; m_source.rom(shelves, at) != 0xff; at += 3){
            if (m_source.rom(shelves, at) == ram(wCurMapTileset) && m_source.rom(shelves, at + 1) == next){
                const auto found = m_hidden.find("Bookshelf");
                ram(wHiddenEventFunctionArgument) = m_source.rom(shelves, at + 2);
                if (found != m_hidden.end()){
                    found->second();
                }
                return true;
            }
        }
    }
    const auto doors = m_hidden.find("CardKey");
    if (doors != m_hidden.end()){
        doors->second();
    }
    return false;
}

void Game::press_a(){
    if (hidden_event()){
        return;
    }
    const int text = text_in_front(true);
    if (text){
        update_people();
        display_text(text);
    }
}


// ---------------------------------------------------------------------------
//  Boulders
// ---------------------------------------------------------------------------

void Game::boulder_push(){
    if (!bit(wStatusFlags1, "BIT_STRENGTH_ACTIVE")){
        return;
    }
    const auto over = [&]{
        set_bit(wMiscFlags, "BIT_BOULDER_DUST", false);
        set_bit(wMiscFlags, "BIT_TRIED_PUSH_BOULDER", false);
    };
    const Spot ahead = in_front();
    int boulder = 0;
    for (int number = 1; number <= ram(wNumSprites) && !boulder; number++){
        const Spot there = person_at(number);
        if (ram(person_address(number, 2)) != 0xff && there.x == ahead.x && there.y == ahead.y){
            boulder = number;
        }
    }
    ram(wBoulderSpriteIndex) = (uint8_t)boulder;
    if (!boulder || ram(wMapSpriteData + (boulder - 1) * 2) != BOULDER){
        over();
        return;
    }
    ram(person_address(boulder, 1)) &= 0x7f;
    if (!bit(wMiscFlags, "BIT_TRIED_PUSH_BOULDER")){
        set_bit(wMiscFlags, "BIT_TRIED_PUSH_BOULDER");
        return;
    }
    if (!(ram(hJoyHeld) & KEY_ARROWS)){
        return;
    }
    const Spot behind = in_front(2);
    const int next = tile_in_map(behind.x, behind.y);
    const int from = tile_in_map(ram(wXCoord), ram(wYCoord));
    bool stops = !passable(next) || pair_collision("TilePairCollisionsLand", from, next) || next == 0x15;
    for (int number = 1; number <= ram(wNumSprites); number++){
        const Spot there = person_at(number);
        stops |= ram(person_address(number, 2)) != 0xff && number != boulder && there.x == behind.x && there.y == behind.y;
    }
    if (stops){
        over();
        return;
    }
    const int look = facing();
    const int key = look == FACE_UP ? KEY_UP : look == FACE_DOWN ? KEY_DOWN : look == FACE_LEFT ? KEY_LEFT : KEY_RIGHT;
    if (!(ram(hJoyHeld) & key)){
        return;
    }
    set_bit(wMiscFlags, "BIT_BOULDER_DUST");
    person_walks(boulder, look == FACE_UP ? "U" : look == FACE_DOWN ? "D" : look == FACE_LEFT ? "L" : "R");
    delay(24);
    ram(hJoyHeld) = 0;
    ram(wJoyIgnore) = 0;
    over();
    set_bit(wMiscFlags, "BIT_PUSHED_BOULDER");
    ram(hSpriteIndex) = (uint8_t)boulder;
}


}
}
