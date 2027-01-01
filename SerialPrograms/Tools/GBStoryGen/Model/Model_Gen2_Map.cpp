/*  Game Boy Story Generator: Gold, Silver, Crystal: maps and what happens on them
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  After engine/overworld/events.asm, warp_connection.asm, map_setup.asm and
 *  wildmons.asm of the disassembly. Nearly everything that happens is a script,
 *  also a warp or a wild Pokemon: this finds which one, _Script.cpp runs it.
 *
 */

#include <algorithm>
#include "Model_Gen2_Game.h"

namespace GBStoryGen{
namespace Gen2{


int Game::script(const char* label) const{
    const int line = text().find(label);
    if (line < 0){
        const_cast<Game*>(this)->note(std::string("script ") + label);
    }
    return line;
}
bool Game::outdoors(int environment) const{
    return environment == 1 || environment == 2;                                        //  TOWN, ROUTE
}
bool Game::indoors(int environment) const{
    return environment == 3 || environment == 4 || environment == 6 || environment == 7;    //  INDOOR, CAVE, GATE, DUNGEON
}


//
//  The loop
//

Task<void> Game::overworld(){
    while (m_kept.on_map != 0){
        if (get(m_at.wMapStatus) != 2){
            co_await enter_map();
            continue;
        }
        remember();
        if (events_on()){
            update_time();
            poll();
        }
        int line = handle_queue();
        if (events_on()){
            if (line < 0){
                line = tile_events();
            }
            if (line < 0 && m_kept.mem_script >= 0){
                line = m_kept.mem_script;
                m_kept.mem_script = -1;
            }
            if (line < 0){
                const int scene = scene_of(m_kept.map);
                const std::vector<SceneScript>& scenes = map().scenes;
                if (scene >= 0 && scene < (int)scenes.size() && (scene >= 8 || (m_no_scene[(size_t)m_kept.map] >> scene & 1) == 0)){
                    m_deferred = -1;
                    co_await run_label(scenes[(size_t)scene].script);
                    line = m_deferred;
                }
            }
            if (line < 0){
                line = player_input();
            }
            set(m_at.wEnabledPlayerEvents, 0);
        }
        if (line >= 0){
            set(m_at.wScriptRunning, 0xff);
            m_warp_check = false;
            co_await run_script(line);
            set(m_at.wScriptRunning, 0);
            if (m_warp_check){
                set(m_at.wEnabledPlayerEvents, 0xff);
            }
            if (m_kept.on_map == 0){
                break;
            }
            if (get(m_at.wMapStatus) != 2){
                continue;
            }
        }
        overworld_step();
        co_await Frames{2};
        check_player_state();
    }
}

Task<void> Game::fade(int frames){
    co_await Frames{frames};
}


//
//  Events
//

int Game::load_trainer(int object){
    set(m_at.hLastTalked, object);
    const int index = object - 1;
    if (index < 0 || index >= (int)map().objects.size()){
        return -1;
    }
    int line = text().find(map().objects[(size_t)index].script);
    while (line >= 0 && line < text().size() && text().line(line).word.empty()){
        line++;
    }
    m_trainer_line = line;
    set(text().address("wRunningTrainerBattleScript"), 0);
    return line;
}
int Game::check_trainers(){
    for (int c = 1; c < 16; c++){
        if (listed(c, Listed::SPRITE) == 0 || (listed(c, Listed::TYPE) & 15) != 2 || listed(c, Listed::BODY) == 0xff){
            continue;
        }
        const int number = listed(c, Listed::BODY);
        const int x = body(0, Body::X) - body(number, Body::X);
        const int y = body(0, Body::Y) - body(number, Body::Y);
        if ((x != 0) == (y != 0)){
            continue;
        }
        const int distance = std::abs(x + y);
        const int way = y > 0 ? DOWN : y < 0 ? UP : x < 0 ? LEFT : RIGHT;
        if ((body(number, Body::DIRECTION) >> 2 & 3) != way || listed(c, Listed::SIGHT) < distance){
            continue;
        }
        const int before = m_trainer_line;
        const int line = load_trainer(c);
        if (line < 0 || text().line(line).word != "trainer" || event((int)value(text().arguments(line)[2]))){
            m_trainer_line = before;
            continue;
        }
        set(m_at.wSeenTrainerDistance, distance);
        set(m_at.wSeenTrainerDirection, way << 2);
        return script("SeenByTrainerScript");
    }
    return -1;
}

int Game::warp_here() const{
    const int tile = body(0, Body::TILE);
    if (tile != 0x60 && tile != 0x68 && (tile & 0xf0) != 0x70){
        return 0;
    }
    const std::vector<Warp>& warps = map().warps;
    for (size_t c = 0; c < warps.size(); c++){
        if (warps[c].x == get(m_at.wXCoord) && warps[c].y == get(m_at.wYCoord)){
            return (int)c + 1;
        }
    }
    return 0;
}
bool Game::use_warp(int warp){
    const Warp& one = map().warps[(size_t)warp - 1];
    if (one.warp == 0xff || one.warp == -1){
        set(m_at.wNextWarp, get(m_at.wBackupWarpNumber));
        set(m_at.wNextMapGroup, get(m_at.wBackupMapGroup));
        set(m_at.wNextMapNumber, get(m_at.wBackupMapNumber));
    }else{
        set(m_at.wNextWarp, one.warp);
        set(m_at.wNextMapGroup, one.group);
        set(m_at.wNextMapNumber, one.number);
    }
    set(m_at.wPrevWarp, warp);
    set(m_at.wPrevMapGroup, get(m_at.wMapGroup));
    set(m_at.wPrevMapNumber, get(m_at.wMapNumber));
    return true;
}

int Game::tile_events(){
    const int trainer = check_trainers();
    if (trainer >= 0){
        return trainer;
    }
    const int enabled = get(m_at.wEnabledPlayerEvents);
    const int x = player_x();
    const int y = player_y();
    if ((enabled >> number("PLAYEREVENTS_WARPS_AND_CONNECTIONS") & 1) != 0){
        const int way = get(m_at.wPlayerStepDirection);
        if ((way == DOWN && y == get(m_at.wMapHeight) * 2) || (way == UP && (y & 0xff) == 0xff) ||
            (way == LEFT && (x & 0xff) == 0xff) || (way == RIGHT && x == get(m_at.wMapWidth) * 2)
        ){
            return script("EdgeWarpScript");
        }
        const int tile = body(0, Body::TILE);
        const int warp = warp_here();
        if (warp > 0 && tile != 0x70 && tile != 0x76 && tile != 0x78 && tile != 0x7e && use_warp(warp)){
            return script(tile == 0x60 || tile == 0x68 ? "FallIntoMapScript" : "WarpToNewMapScript");
        }
    }
    if ((enabled >> number("PLAYEREVENTS_COORD_EVENTS") & 1) != 0){
        const int scene = scene_of(m_kept.map);
        for (const CoordEvent& one : map().coords){
            if (one.x == x && one.y == y && (one.scene == 0xff || one.scene == -1 || one.scene == scene)){
                return script(one.script.c_str());
            }
        }
    }
    if ((enabled >> number("PLAYEREVENTS_COUNT_STEPS") & 1) != 0){
        const int line = count_step();
        if (line >= 0){
            return line;
        }
    }
    if ((enabled >> number("PLAYEREVENTS_WILD_ENCOUNTERS") & 1) != 0){
        return wild_encounter();
    }
    return -1;
}

int Game::player_input(){
    const int moved = player_movement();
    if (moved == number("PLAYERMOVEMENT_WARP")){
        return script("WarpToNewMapScript");
    }
    if (moved == number("PLAYERMOVEMENT_TURN")){
        return script("ChangeDirectionScript");
    }
    if (moved == number("PLAYERMOVEMENT_FORCE_TURN")){
        return script("Script_ForcedMovement");
    }
    if (moved == number("PLAYERMOVEMENT_CONTINUE") || moved == number("PLAYERMOVEMENT_EXIT_WATER")){
        return -1;
    }
    const int tile = body(0, Body::TILE);
    if (get(m_at.wPlayerTurningDirection) != 0 && (tile == 0x23 || tile == 0x2b)){
        return -1;
    }
    int line = -1;
    if (pressed(A)){
        line = press_a();
    }
    if (line < 0 && pressed(START)){
        line = script("StartMenuScript");
    }
    if (line < 0 && pressed(SELECT)){
        line = script("SelectMenuScript");
    }
    if (line >= 0){
        stop_player();
    }
    return line;
}

int Game::press_a(){
    const int way = facing();
    int x = body(0, Body::X) + step_x(way);
    int y = body(0, Body::Y) + step_y(way);
    const int tile = facing_tile();
    if (tile == 0x90 || tile == 0x98){
        //  Over a counter.
        x += step_x(way);
        y += step_y(way);
    }
    const int person = body_at(x, y, 0);
    if (person >= 0 && body(person, Body::WALKING) == 0xff && body(person, Body::INDEX) < 16){
        const int object = body(person, Body::INDEX);
        set(m_at.hLastTalked, object);
        const size_t index = (size_t)object - 1;
        const int type = listed(object, Listed::TYPE) & 15;
        if (object > 0 && index < map().objects.size()){
            const ObjectEvent& one = map().objects[index];
            if (type == 0){
                return script(one.script.c_str());
            }
            if (type == 1){
                const int line = text().find(one.script);
                const std::vector<std::string> arguments = text().arguments(line);
                set(text().address("wItemBallItemID"), value(arguments[0]));
                set(text().address("wItemBallQuantity"), arguments.size() > 1 ? value(arguments[1]) : 1);
                return script("FindItemInBallScript");
            }
            if (type == 2){
                (void)load_trainer(object);
                set(m_at.wSeenTrainerDistance, 1);
                set(m_at.wSeenTrainerDirection, 0xff);
                return script("TalkToTrainerScript");
            }
        }
    }
    const int front_x = player_x() + step_x(way);
    const int front_y = player_y() + step_y(way);
    for (const BgEvent& sign : map().signs){
        if (sign.x != front_x || sign.y != front_y){
            continue;
        }
        const int WAYS[5] = {-1, UP, DOWN, RIGHT, LEFT};
        if (sign.type < 5){
            if (WAYS[sign.type] >= 0 && WAYS[sign.type] != way){
                break;
            }
            return script(sign.script.c_str());
        }
        const int line = text().find(sign.script);
        if (line < 0){
            break;
        }
        const std::vector<std::string> arguments = text().arguments(line);
        if (sign.type == 7){
            //  hiddenitem ITEM, FLAG
            const int flag = (int)value(arguments[1]);
            if (event(flag)){
                break;
            }
            set(text().address("wHiddenItemID"), value(arguments[0]));
            set16(text().address("wHiddenItemEvent"), flag);
            return script("HiddenItemScript");
        }
        if (sign.type == 5 || sign.type == 6){
            //  conditional_event FLAG, script
            if (event((int)value(arguments[0])) != (sign.type == 5)){
                break;
            }
            return text().find_from(line, arguments[1]);
        }
        break;
    }
    return tile_script(tile);
}

int Game::tile_script(int tile){
    static const std::pair<const char*, const char*> SIMPLE[] = {
        {"COLL_BOOKSHELF", "MagazineBookshelfScript"}, {"COLL_PC", "PCScript"}, {"COLL_RADIO", "Radio1Script"}, {"COLL_TOWN_MAP", "TownMapScript"},
        {"COLL_MART_SHELF", "MerchandiseShelfScript"}, {"COLL_TV", "TVScript"}, {"COLL_WINDOW", "WindowScript"}, {"COLL_INCENSE_BURNER", "IncenseBurnerScript"},
    };
    for (const auto& one : SIMPLE){
        if (tile == number(one.first)){
            return script(one.second);
        }
    }
    const auto may = [&](const char* move_name, const char* flag){
        return field_move_member(move_name) >= 0 && badge(flag);
    };
    if (tile == 0x12 || tile == 0x1a){
        return script(may("CUT", "ENGINE_HIVEBADGE") ? "AskCutScript" : "CantCutScript");
    }
    if (tile == 0x24 || tile == 0x2c){
        return script(may("WHIRLPOOL", "ENGINE_GLACIERBADGE") ? "Script_AskWhirlpoolOW" : "Script_MightyWhirlpool");
    }
    if (tile == 0x33){
        return script(may("WATERFALL", "ENGINE_RISINGBADGE") && facing() == UP ? "Script_AskWaterfall" : "Script_CantDoWaterfall");
    }
    if (tile == 0x15 || tile == 0x1d){
        return field_move_member("HEADBUTT") >= 0 ? script("AskHeadbuttScript") : -1;
    }
    const int state = get(m_at.wPlayerState);
    if (state != 4 && state != 8 && permission(tile) == 1 && may_leave(facing()) && may("SURF", "ENGINE_FOGBADGE") &&
        (get(m_at.wBikeFlags) & 1 << number("BIKEFLAGS_ALWAYS_ON_BIKE_F")) == 0
    ){
        const int member = field_move_member("SURF");
        set(text().address("wSurfingPlayerState"), species_of(member) == number("PIKACHU") ? 8 : 4);
        return script("AskSurfScript");
    }
    return -1;
}


//
//  Counting steps
//

int Game::count_step(){
    //  Calls that a script asked for.
    const int call = get(m_at.wSpecialPhoneCallID);
    if (call != 0){
        int count = 0;
        for (int c = text().find("SpecialPhoneCallList"); c >= 0 && c < text().size() && text().line(c).word != "end_of_file"; c++){
            if (text().line(c).word != "specialcall" || ++count != call){
                continue;
            }
            const std::vector<std::string> arguments = text().arguments(c);
            if (arguments[0] == "SpecialCallWhereverYouAre" || outdoors(map().environment)){
                m_call_contact = (int)value(arguments[1]);
                m_call_script = text().find(arguments[2]);
                return text().find("CheckSpecialPhoneCall.script");
            }
            break;
        }
    }
    const int repel = get(m_at.wRepelEffect);
    if (repel != 0){
        set(m_at.wRepelEffect, repel - 1);
        if (repel == 1){
            return script("RepelWoreOffScript");
        }
    }
    set(m_at.wPoisonStepCount, get(m_at.wPoisonStepCount) + 1);
    set(m_at.wStepCount, get(m_at.wStepCount) + 1);
    if (get(m_at.wStepCount) == 0){
        //  Every second time.
        const int place = text().address("wHappinessStepCount");
        set(place, (get(place) + 1) & 1);
        for (int c = 0; c < team_size() && get(place) == 0; c++){
            const int friendly = get(mon(c) + Mon::HAPPINESS);
            if (!is_egg(c) && friendly < 255){
                set(mon(c) + Mon::HAPPINESS, friendly + 1);
            }
        }
    }
    if (get(m_at.wStepCount) == 0x80){
        for (int c = 0; c < team_size(); c++){
            const int left = get(mon(c) + Mon::HAPPINESS);
            if (is_egg(c) && left > 0){
                set(mon(c) + Mon::HAPPINESS, left - 1);
                if (left == 1){
                    return script("HatchEggScript");
                }
            }
        }
    }
    if (get(m_at.wPoisonStepCount) >= 4){
        set(m_at.wPoisonStepCount, 0);
        bool fainted = false;
        poison_step(fainted);
        if (fainted){
            return text().find("DoPoisonStep.Script_MonFaintedToPoison");
        }
    }
    //  The owner of the bicycle shop calls after 1024 steps on it.
    const int bit = 1 << number("STATUSFLAGS2_BIKE_SHOP_CALL_F");
    if ((get(m_at.wStatusFlags2) & bit) != 0 && get(m_at.wPlayerState) == 1 && map().no_phone == 0){
        const int steps = std::min(0xffff, big(m_at.wBikeStep, 2) + 1);
        set_big(m_at.wBikeStep, 2, steps);
        if (steps >= 1024 && get(m_at.wSpecialPhoneCallID) == 0){
            set(m_at.wSpecialPhoneCallID, number("SPECIALCALL_BIKESHOP"));
            set(m_at.wStatusFlags2, get(m_at.wStatusFlags2) & ~bit);
        }
    }
    return -1;
}
void Game::poison_step(bool& fainted){
    const int flags = text().address("wPoisonStepPartyFlags");
    for (int c = 0; c < 6; c++){
        set(flags + c, 0);
        if (c >= team_size() || (get(mon(c) + Mon::STATUS) & 8) == 0 || hp_of(c) == 0 || is_egg(c)){
            continue;
        }
        const int left = hp_of(c) - 1;
        set_big(mon(c) + Mon::HP, 2, left);
        set(flags + c, left == 0 ? 2 : 1);
        if (left == 0){
            set(mon(c) + Mon::STATUS, 0);
            fainted = true;
        }
    }
}


//
//  Wild Pokemon
//

bool Game::can_meet() const{
    if ((get(m_at.wStatusFlags) & 1 << number("STATUSFLAGS_NO_WILD_ENCOUNTERS_F")) != 0){
        return false;
    }
    const int tile = body(0, Body::TILE);
    const int environment = get(m_at.wEnvironment);
    if (environment != 4 && environment != 7){
        const int GRASS[] = {0x08, 0x18, 0x14, 0x28, 0x29, 0x48, 0x49, 0x4a, 0x4b, 0x4c};
        if (std::find(std::begin(GRASS), std::end(GRASS), tile) == std::end(GRASS)){
            return false;
        }
    }
    return tile != 0x23 && tile != 0x2b;
}
int Game::wild_encounter(){
    const int cooldown = get(m_at.wWildEncounterCooldown);
    if (cooldown > 0){
        set(m_at.wWildEncounterCooldown, cooldown - 1);
        if (cooldown > 1){
            return -1;
        }
    }
    return can_meet() && meet_wild() ? script("WildBattleScript") : -1;
}
bool Game::meet_wild(){
    const bool water = permission(body(0, Body::TILE)) == 1;
    const std::map<int, Wild>& table = water ? m_data->water : m_data->grass;
    const auto found = table.find(m_kept.map);
    if (found == table.end()){
        return false;
    }
    const int time = time_of_day();
    int rate = found->second.rates[time];
    for (int c = 0; c < team_size(); c++){
        if (get(mon(c) + Mon::ITEM) == number("CLEANSE_TAG")){
            rate /= 2;
            break;
        }
    }
    if (random(256) >= rate){
        return false;
    }
    int level = 0;
    int kind = 0;
    if (!water){
        //  Raikou, Entei (and Suicune in Gold and Silver) on their way.
        const int one = random(100) & 3;
        const int place = m_at.wRoamMon1 + 7 * (one - 1);
        if (one != 0 && get(place) != 0 && get(place + 2) == get(m_at.wMapGroup) && get(place + 3) == get(m_at.wMapNumber)){
            kind = get(place);
            level = get(place + 1);
            set(m_at.wBattleType, number("BATTLETYPE_ROAMING"));
        }
    }
    if (kind == 0){
        const int GRASS_CHANCES[7] = {30, 60, 80, 90, 95, 99, 100};
        const int WATER_CHANCES[3] = {60, 90, 100};
        const int roll = random(100) + 1;
        const std::vector<std::pair<int, int>>& mons = found->second.mons[time];
        size_t slot = 0;
        while (slot + 1 < mons.size() && roll > (water ? WATER_CHANCES[slot] : GRASS_CHANCES[slot])){
            slot++;
        }
        if (mons.empty()){
            return false;
        }
        level = mons[slot].first;
        kind = mons[slot].second;
        if (water){
            const int more = random(256);
            level += more < 89 ? 0 : more < 166 ? 1 : more < 217 ? 2 : more < 242 ? 3 : 4;
        }
        if (kind == number("UNOWN") && get(text().address("wUnlockedUnowns")) == 0){
            return false;
        }
    }
    set(m_at.wCurPartyLevel, level);
    if (get(m_at.wRepelEffect) != 0){
        for (int c = 0; c < team_size(); c++){
            if (hp_of(c) > 0){
                if (level < get(mon(c) + Mon::LEVEL)){
                    set(m_at.wBattleType, 0);
                    return false;
                }
                break;
            }
        }
    }
    set(m_at.wTempWildMonSpecies, kind);
    return true;
}
void Game::move_roamers(bool jump){
    //  Rows of RoamMaps: a map and those that can be reached from it.
    std::vector<std::vector<std::pair<int, int>>> rows;
    for (int c = text().find("RoamMaps"); c >= 0 && c < text().size() && text().line(c).word != "end_of_file"; c++){
        if (text().line(c).word != "roam_map"){
            continue;
        }
        std::vector<std::pair<int, int>> row;
        for (const std::string& name : text().arguments(c)){
            const int index = m_data->map_index(name);
            if (index >= 0){
                row.emplace_back(m_data->maps[(size_t)index].group, m_data->maps[(size_t)index].number);
            }
        }
        if (!row.empty()){
            rows.push_back(std::move(row));
        }
    }
    for (int c = 0; c < 3 && !rows.empty(); c++){
        const int place = m_at.wRoamMon1 + 7 * c;
        if (get(place) == 0 || get(place + 2) == 0){
            continue;
        }
        const std::pair<int, int> now(get(place + 2), get(place + 3));
        const auto row = std::find_if(rows.begin(), rows.end(), [&](const auto& one){ return one[0] == now; });
        std::pair<int, int> next = now;
        if (jump || row == rows.end() || row->size() < 2 || random(32) == 0){
            next = rows[(size_t)random((int)rows.size())][0];
        }else{
            next = (*row)[(size_t)(1 + random((int)row->size() - 1))];
        }
        set(place + 2, next.first);
        set(place + 3, next.second);
    }
}


//
//  A map comes
//

int Game::scene_of(int map_index) const{
    const auto found = m_data->scene_variables.find(map_index);
    return found == m_data->scene_variables.end() ? -1 : get(found->second);
}
void Game::set_scene(int map_index, int scene){
    const auto found = m_data->scene_variables.find(map_index);
    if (found == m_data->scene_variables.end()){
        return;
    }
    if (get(found->second) != scene){
        tell("scene of " + m_data->maps[(size_t)map_index].constant + ": " + std::to_string(scene));
    }
    set(found->second, scene);
}

void Game::load_map_data(bool skip_objects){
    m_kept.map = m_data->map_index(get(m_at.wMapGroup), get(m_at.wMapNumber));
    if (m_kept.map < 0){
        note("map " + std::to_string(get(m_at.wMapGroup)) + "." + std::to_string(get(m_at.wMapNumber)));
        m_kept.map = m_data->map_index("NEW_BARK_TOWN");
    }
    const Map& now = map();
    set(m_at.wMapWidth, now.width);
    set(m_at.wMapHeight, now.height);
    set(m_at.wMapTileset, now.tileset);
    set(m_at.wEnvironment, now.environment);
    set(m_at.wMapBorderBlock, now.border);
    const Symbol* const tiles = text().symbol(m_data->tilesets[(size_t)now.tileset].name + "Coll");
    if (tiles != nullptr){
        set(m_at.wTilesetCollisionBank, tiles->bank);
        set16(m_at.wTilesetCollisionAddress, tiles->address);
    }
    set(m_at.wCurMapSceneScriptCount, (int)now.scenes.size());
    if (skip_objects){
        return;
    }
    for (int c = Body::LENGTH; c < 13 * Body::LENGTH; c++){
        set(m_at.wObjectStructs + c, 0);
    }
    for (int c = 1; c < 16; c++){
        for (int k = 0; k < Listed::LENGTH; k++){
            listed(c, k) = 0;
        }
        listed(c, Listed::BODY) = 0xff;
        if ((size_t)c > now.objects.size()){
            continue;
        }
        const ObjectEvent& one = now.objects[(size_t)c - 1];
        listed(c, Listed::SPRITE) = (uint8_t)one.sprite;
        listed(c, Listed::Y) = (uint8_t)(one.y + 4);
        listed(c, Listed::X) = (uint8_t)(one.x + 4);
        listed(c, Listed::MOVEMENT) = (uint8_t)one.movement;
        listed(c, Listed::RADIUS) = (uint8_t)(one.radius_y << 4 | one.radius_x);
        listed(c, Listed::HOUR1) = (uint8_t)one.hour_from;
        listed(c, Listed::HOUR2) = (uint8_t)one.hour_to;
        listed(c, Listed::TYPE) = (uint8_t)(one.palette << 4 | one.type);
        listed(c, Listed::SIGHT) = (uint8_t)one.range;
        set16(m_at.wMapObjects + c * Listed::LENGTH + Listed::SCRIPT, text().address(one.script));
        set16(m_at.wMapObjects + c * Listed::LENGTH + Listed::FLAG, one.flag);
    }
}

void Game::write_blocks(){
    const Map& now = map();
    const int stride = now.width + 6;
    const auto block = [&](const Map& of, int x, int y){
        return of.blocks[(size_t)(y * of.width + x)];
    };
    for (int y = -3; y < now.height + 3; y++){
        for (int x = -3; x < now.width + 3; x++){
            int value_here = now.border;
            if (x >= 0 && x < now.width && y >= 0 && y < now.height){
                value_here = block(now, x, y);
            }else{
                //  What the next map has there.
                const int side = y < 0 ? 0 : y >= now.height ? 1 : x < 0 ? 2 : 3;
                const Connection& link = now.connections[side];
                if (link.there && link.map >= 0){
                    const Map& other = m_data->maps[(size_t)link.map];
                    const int there_x = side < 2 ? x - link.offset : side == 2 ? other.width + x : x - now.width;
                    const int there_y = side >= 2 ? y - link.offset : side == 0 ? other.height + y : y - now.height;
                    if (there_x >= 0 && there_x < other.width && there_y >= 0 && there_y < other.height){
                        value_here = block(other, there_x, there_y);
                    }
                }
            }
            set(m_at.wOverworldMapBlocks + (y + 3) * stride + x + 3, value_here);
        }
    }
    m_dirty = true;
}
void Game::change_block(int x, int y, int block){
    set(block_place(x, y), block);
    m_dirty = true;
}

Task<void> Game::callback(int type){
    for (const Callback& one : map().callbacks){
        if (one.type == type){
            co_await run_label(one.script);
        }
    }
}

int Game::spawn_of(int group, int number) const{
    for (size_t c = 0; c < m_data->spawns.size(); c++){
        if (m_data->spawns[c].group == group && m_data->spawns[c].number == number){
            return (int)c;
        }
    }
    return -1;
}
void Game::enter_spawn(){
    const size_t spawn = (size_t)get(m_at.wDefaultSpawnpoint);
    if (spawn >= m_data->spawns.size()){
        return;
    }
    const SpawnPoint& one = m_data->spawns[spawn];
    set(m_at.wMapGroup, one.group);
    set(m_at.wMapNumber, one.number);
    set(m_at.wXCoord, one.x);
    set(m_at.wYCoord, one.y);
}
void Game::enter_warp(){
    const int next = m_data->map_index(get(m_at.wNextMapGroup), get(m_at.wNextMapNumber));
    if (next < 0){
        note("warp to " + std::to_string(get(m_at.wNextMapGroup)) + "." + std::to_string(get(m_at.wNextMapNumber)));
        return;
    }
    const Map& there = m_data->maps[(size_t)next];
    if (outdoors(get(m_at.wEnvironment)) && indoors(there.environment)){
        const int before = m_data->map_index(get(m_at.wPrevMapGroup), get(m_at.wPrevMapNumber));
        const std::string from = before >= 0 ? m_data->maps[(size_t)before].constant : "";
        if (from != "MOUNT_MOON_SQUARE" && from != "TIN_TOWER_ROOF"){
            set(m_at.wDigWarpNumber, get(m_at.wPrevWarp));
            set(m_at.wDigMapGroup, get(m_at.wPrevMapGroup));
            set(m_at.wDigMapNumber, get(m_at.wPrevMapNumber));
        }
        const std::string& tiles = m_data->tilesets[(size_t)there.tileset].name;
        if (tiles == "TilesetPokecenter" || tiles == "TilesetPokeComCenter"){
            set(m_at.wLastSpawnMapGroup, get(m_at.wPrevMapGroup));
            set(m_at.wLastSpawnMapNumber, get(m_at.wPrevMapNumber));
        }
    }
    set(m_at.wWarpNumber, get(m_at.wNextWarp));
    set(m_at.wMapGroup, get(m_at.wNextMapGroup));
    set(m_at.wMapNumber, get(m_at.wNextMapNumber));
}
void Game::warp_place(){
    const size_t warp = (size_t)get(m_at.wWarpNumber) - 1;
    if (warp >= map().warps.size()){
        note("warp " + std::to_string(warp + 1) + " of " + map().constant);
        return;
    }
    const Warp& one = map().warps[warp];
    set(m_at.wXCoord, one.x);
    set(m_at.wYCoord, one.y);
    if (one.warp == 0xff || one.warp == -1){
        set(m_at.wBackupWarpNumber, get(m_at.wPrevWarp));
        set(m_at.wBackupMapGroup, get(m_at.wPrevMapGroup));
        set(m_at.wBackupMapNumber, get(m_at.wPrevMapNumber));
    }
}
void Game::enter_connection(){
    const int way = get(m_at.wPlayerStepDirection);
    if (way > 3){
        return;
    }
    const int SIDE[4] = {1, 0, 2, 3};
    const Connection& link = map().connections[SIDE[way]];
    if (!link.there || link.map < 0){
        note("no map " + std::to_string(way) + " of " + map().constant);
        return;
    }
    const Map& there = m_data->maps[(size_t)link.map];
    if (way == UP || way == DOWN){
        set(m_at.wXCoord, get(m_at.wXCoord) - 2 * link.offset);
        set(m_at.wYCoord, way == UP ? there.height * 2 - 1 : 0);
    }else{
        set(m_at.wYCoord, get(m_at.wYCoord) - 2 * link.offset);
        set(m_at.wXCoord, way == LEFT ? there.width * 2 - 1 : 0);
    }
    set(m_at.wMapGroup, there.group);
    set(m_at.wMapNumber, there.number);
}

void Game::refresh_player(){
    const int x = get(m_at.wXCoord) + 4;
    const int y = get(m_at.wYCoord) + 4;
    body(0, Body::X) = body(0, Body::LAST_X) = listed(0, Listed::X) = (uint8_t)x;
    body(0, Body::Y) = body(0, Body::LAST_Y) = listed(0, Listed::Y) = (uint8_t)y;
}
void Game::spawn_player(){
    set(m_at.wObjectFollow_Leader, 0xff);
    set(m_at.wObjectFollow_Follower, 0xff);
    listed(0, Listed::SPRITE) = 1;
    listed(0, Listed::MOVEMENT) = (uint8_t)number("SPRITEMOVEDATA_PLAYER");
    listed(0, Listed::RADIUS) = 0xff;
    listed(0, Listed::HOUR1) = 0xff;
    listed(0, Listed::HOUR2) = 0xff;
    set16(m_at.wMapObjects + Listed::FLAG, 0xffff);
    listed(0, Listed::X) = (uint8_t)(get(m_at.wXCoord) + 4);
    listed(0, Listed::Y) = (uint8_t)(get(m_at.wYCoord) + 4);
    place_body(0, 0);
    set(m_at.wPlayerNextMovement, 0x3e);
    set(m_at.wPlayerTurningDirection, 0);
}
void Game::check_player_sprite(){
    const int state = get(m_at.wPlayerState);
    const int tile = collision(player_x(), player_y());
    if ((get(m_at.wBikeFlags) & 1 << number("BIKEFLAGS_ALWAYS_ON_BIKE_F")) != 0){
        set(m_at.wPlayerState, 1);
    }else if (permission(tile) == 1){
        if (state != 4 && state != 8){
            set(m_at.wPlayerState, 4);
        }
    }else if (state == 4 || state == 8){
        set(m_at.wPlayerState, 0);
    }else if (state == 1){
        const int environment = map().environment;
        if (environment == 3 || environment == 5 || environment == 7){
            set(m_at.wPlayerState, 0);
        }
    }
}

Task<void> Game::enter_map(){
    const int method = get(m_at.hMapEntryMethod);
    const auto is = [&](const char* name){ return method == (number(name) & 0xff); };
    const bool connection = is("MAPSETUP_CONNECTION");
    const bool warp = is("MAPSETUP_DOOR") || is("MAPSETUP_FALL") || is("MAPSETUP_TRAIN");
    const bool goes_on = is("MAPSETUP_CONTINUE");
    const bool same = is("MAPSETUP_RELOADMAP") || is("MAPSETUP_LINKRETURN") || is("MAPSETUP_SUBMENU");
    set(m_at.wMapStatus, 1);
    set(m_at.wWildEncounterCooldown, 5);
    if (!connection && !goes_on){
        co_await fade(12);
    }
    if (is("MAPSETUP_FLY") || is("MAPSETUP_TELEPORT")){
        move_roamers(true);
    }
    const bool whole_new = !connection && !warp && !goes_on && !same;
    if (connection){
        enter_connection();
    }else if (warp){
        enter_warp();
    }else if (whole_new){
        enter_spawn();
    }
    if (!same){
        load_map_data(goes_on);
    }
    if (warp){
        warp_place();
    }
    if (!same && !goes_on){
        //  HandleNewMap
        set(m_at.wEventFlags, 0);
        if (outdoors(map().environment)){
            set(m_at.wStatusFlags, get(m_at.wStatusFlags) & ~(1 << number("STATUSFLAGS_FLASH_F")));
        }
        set(m_at.wBikeFlags, 0);
        tell("map " + map().constant + " at (" + std::to_string(get(m_at.wXCoord)) + ", " + std::to_string(get(m_at.wYCoord)) + ")");
        co_await callback(number("MAPCALLBACK_NEWMAP"));
    }
    if (!same){
        //  HandleContinueMap
        for (int32_t& line : m_kept.queue_line){
            line = -1;
        }
        co_await callback(number("MAPCALLBACK_CMDQUEUE"));
        set(m_at.wMapTimeOfDay, map().palette);
    }
    if (whole_new){
        spawn_player();
    }
    if (!same && !goes_on){
        refresh_player();
    }
    write_blocks();
    co_await callback(number("MAPCALLBACK_TILES"));
    if (!same && !goes_on){
        co_await callback(number("MAPCALLBACK_OBJECTS"));
        load_masks();
        show_objects();
    }
    body(0, Body::TILE) = (uint8_t)collision(player_x(), player_y());
    if (!connection && !is("MAPSETUP_SUBMENU")){
        check_player_sprite();
        co_await fade(goes_on ? 30 : 24);
    }
    if (warp || connection){
        move_roamers(false);
    }
    m_dirty = true;
    set(m_at.wEnabledPlayerEvents, connection ? 0xff : 0);
    if (is("MAPSETUP_RELOADMAP")){
        set(m_at.wPoisonStepCount, 0);
    }
    set(m_at.hMapEntryMethod, 0);
    set(m_at.wMapStatus, 2);
}

//  Stones that fall down holes.
int Game::handle_queue(){
    for (const int32_t table : m_kept.queue_line){
        for (int c = table; c >= 0 && c < text().size() && text().line(c).word == "stonetable"; c++){
            const std::vector<std::string> arguments = text().arguments(c);
            const int object = object_number(arguments[1]);
            const int number_here = body_of(object);
            const size_t warp = (size_t)value(arguments[0]) - 1;
            if (number_here < 0 || warp >= map().warps.size() || (body(number_here, Body::TILE) & 0xf7) != 0x60 || body(number_here, Body::WALKING) != 0xff){
                continue;
            }
            if (body(number_here, Body::X) - 4 == map().warps[warp].x && body(number_here, Body::Y) - 4 == map().warps[warp].y){
                return text().find_from(c, arguments[2]);
            }
        }
    }
    return -1;
}


}
}
