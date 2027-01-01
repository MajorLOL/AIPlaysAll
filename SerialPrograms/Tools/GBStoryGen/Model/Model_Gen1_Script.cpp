/*  Game Boy Story Generator: the model of Pokemon Red, Blue and Yellow
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the scripts of the maps are written with: people who speak, walk and
 *  fight, things that are given, shops, Pokemon Centers, elevators.
 *
 */

#include <algorithm>
#include "Model_Gen1.h"

namespace GBStoryGen{
namespace Gen1{


// ---------------------------------------------------------------------------
//  Speaking
// ---------------------------------------------------------------------------

void Game::open_text(){
    ram(hWY) = 0;
    ram(wFontLoaded) |= 1;
    ram(wUpdateSpritesEnabled) = 1;
    ram(hFrameCounter) = 30;
    m_no_wait = false;
    m_text_delay = true;
    tiles();
    delay(2);
}
void Game::close_text(bool wait){
    if (wait && !m_no_wait){
        wait_for_button();
    }
    do{
        frame();
        joypad();
    }while (ram(hJoyHeld) & KEY_A);
    ram(hWY) = 0x90;
    frame();
    ram(wFontLoaded) &= 0xfe;
    show_map();
    update_people();
}
//  What a pointer in the list of the map's texts leads to.
void Game::text_of_pointer(int number){
    const int bank = m_source.rom(m_source.label("MapHeaderBanks"), ram(wCurMap));
    const int address = m_source.rom16(bank, little(wCurMapTextPtr) + (number - 1) * 2);
    const std::string& name = m_source.name_at(address < 0x4000 ? 0 : bank, address);
    note("Text: " + name);
    const auto found = m_texts.find(name);
    if (found != m_texts.end()){
        frame_box(0, 12, 19, 17);
        found->second();
        return;
    }
    if (name == "PickUpItemText"){
        frame_box(0, 12, 19, 17);
        pick_up_item();
        return;
    }
    const int first = m_source.rom(bank, address);
    if (first == (c("TX_SCRIPT_MART") & 0xff)){
        shop(address, bank);
        return;
    }
    if (first == (c("TX_SCRIPT_POKECENTER_NURSE") & 0xff)){
        frame_box(0, 12, 19, 17);
        nurse();
        return;
    }
    if (first == (c("TX_SCRIPT_VENDING_MACHINE") & 0xff)){
        frame_box(0, 12, 19, 17);
        vending_machine();
        return;
    }
    if (first == (c("TX_SCRIPT_CABLE_CLUB_RECEPTIONIST") & 0xff)){
        print("_CableClubNPCWelcomeText");
        return;
    }
    if (first == (c("TX_SCRIPT_BILLS_PC") & 0xff) || first == (c("TX_SCRIPT_PLAYERS_PC") & 0xff) || first == (c("TX_SCRIPT_POKECENTER_PC") & 0xff) ||
        first == (c("TX_SCRIPT_PRIZE_VENDOR") & 0xff)
    ){
        frame_box(0, 12, 19, 17);
        m_no_wait = true;                   //  Not in the model: it closes again.
        return;
    }
    if (first == 8){
        //  A script. A trainer's is always the same; of others the first text
        //  that they name.
        std::string header;
        std::string text;
        const std::function<void(const std::string&, int)> look = [&](const std::string& label, int depth){
            for (const std::string& after : m_source.names_after(label)){
                if (header.empty() && after.find("TrainerHeader") != std::string::npos){
                    header = after;
                }
                if (!text.empty() || !m_source.has(after) || after == name ||
                    (after.find("Text") == std::string::npos && after.find("text") == std::string::npos)
                ){
                    continue;
                }
                const int begins = m_source.rom(m_source.label(after));
                if (begins == 0x17 || (begins != 0 && begins < 8)){
                    text = after;
                }else if (depth < 2 && after != "TextScriptEnd" && after != "PrintText"){
                    look(after, depth + 1);
                }
            }
        };
        look(name, 0);
        frame_box(0, 12, 19, 17);
        if (!header.empty()){
            talk_to_trainer(m_source.label(header));
        }else if (!text.empty() && m_source.rom(m_source.label(text)) != 8){
            print_text(m_source.label(text));
        }else{
            note("A script that the model does not have: " + name);
        }
        return;
    }
    print_text(Label{address < 0x4000 ? 0 : bank, address});
}

void Game::display_text(int number){
    m_then = nullptr;
    if (number == 0){
        open_text();
        start_menu();
        return;
    }
    const bool person = number <= ram(wNumSprites);
    uint8_t before = 0;
    if (person){
        before = m_ram[(size_t)person_address(number, 9)];
        update_people();
    }
    open_text();
    ram(hSpriteIndex) = (uint8_t)number;
    ram(wSpriteIndex) = (uint8_t)number;
    m_talking = person ? number : 0;
    text_of_pointer(person ? ram(wMapSpriteData + (number - 1) * 2 + 1) : number);
    const int talked_to = m_talking;
    close_text(true);
    if (talked_to){
        ram(person_address(talked_to, 9)) = before;
    }
    m_talking = 0;
    if (m_then){
        const std::function<void()> what = std::move(m_then);
        m_then = nullptr;
        what();
    }
}
void Game::say(const std::function<void()>& what){
    open_text();
    frame_box(0, 12, 19, 17);
    what();
    close_text(true);
}
void Game::say(const char* label){
    note(std::string("Text: ") + label);
    say([&]{ print(label); });
}


// ---------------------------------------------------------------------------
//  Walking
// ---------------------------------------------------------------------------

void Game::face(int person, int look){ ram(person_address(person, 9)) = (uint8_t)look; }
void Game::put_person(int person, int x, int y){
    ram(person_address2(person, 5)) = (uint8_t)(x + 4);
    ram(person_address2(person, 4)) = (uint8_t)(y + 4);
    ram(person_address(person, 1)) = 0;
}
void Game::maps_frames(int count){
    for (int c = 0; c < count; c += 2){
        delay(2);
        update_people();
    }
}

namespace{

int look_of(char way){
    switch (way){
    case 'D': case 'd': return FACE_DOWN;
    case 'U': case 'u': return FACE_UP;
    case 'L': case 'l': return FACE_LEFT;
    default: return FACE_RIGHT;
    }
}
int dx_of(char way){ return way == 'L' ? -1 : way == 'R' ? 1 : 0; }
int dy_of(char way){ return way == 'U' ? -1 : way == 'D' ? 1 : 0; }

}

//  One step of a person, of the player, or of both; "passes" of two frames. A
//  space: nobody moves. A person walks half as fast as the player.
void Game::walk_step(int person, char way, char player_way, int passes){
    const bool moves = way == 'D' || way == 'U' || way == 'L' || way == 'R';
    const bool player_moves = player_way == 'D' || player_way == 'U' || player_way == 'L' || player_way == 'R';
    if (person && way != ' '){
        face(person, look_of(way));
        if (moves){
            ram(person_address2(person, 5)) = (uint8_t)(ram(person_address2(person, 5)) + dx_of(way));
            ram(person_address2(person, 4)) = (uint8_t)(ram(person_address2(person, 4)) + dy_of(way));
            ram(person_address(person, 1)) = 3;
            ram(person_address2(person, 0)) = (uint8_t)(passes + 1);
        }
    }
    if (player_way != ' '){
        set_player_facing(look_of(player_way));
    }
    if (!moves && !player_moves){
        delay(2);
        return;
    }
    for (int c = 0; c < passes; c++){
        if (player_moves && c < 8){
            ram(wWalkCounter) = (uint8_t)(8 - c);
        }
        delay(2);
        if (player_moves && c == 7){
            ram(wWalkCounter) = 0;
            ram(wXCoord) = (uint8_t)(ram(wXCoord) + dx_of(player_way));
            ram(wYCoord) = (uint8_t)(ram(wYCoord) + dy_of(player_way));
            put_view_pointer();
        }
        update_people();
    }
    if (person){
        ram(person_address(person, 1)) = 1;
    }
}
void Game::person_walks(int person, const std::string& way){
    const uint8_t ignored = ram(wJoyIgnore);
    ram(wJoyIgnore) = 0xff;
    ram(person_address2(person, 6)) = 0;
    set_bit(wStatusFlags5, "BIT_SCRIPTED_NPC_MOVEMENT");
    for (const char one : way){
        walk_step(person, one, ' ', 16);
    }
    set_bit(wStatusFlags5, "BIT_SCRIPTED_NPC_MOVEMENT", false);
    ram(person_address2(person, 6)) = 0xff;
    ram(wJoyIgnore) = ignored;
}
//  Both at the pace of the player.
void Game::person_and_player_walk(int person, const std::string& way, const std::string& player_way){
    const uint8_t ignored = ram(wJoyIgnore);
    ram(wJoyIgnore) = 0xff;
    ram(person_address2(person, 6)) = 0;
    set_bit(wStatusFlags5, "BIT_SCRIPTED_MOVEMENT_STATE");
    for (size_t c = 0; c < std::max(way.size(), player_way.size()); c++){
        walk_step(person, c < way.size() ? way[c] : ' ', c < player_way.size() ? player_way[c] : ' ', 8);
    }
    set_bit(wStatusFlags5, "BIT_SCRIPTED_MOVEMENT_STATE", false);
    ram(person_address2(person, 6)) = 0xff;
    ram(wJoyIgnore) = ignored;
}
void Game::player_walks(const std::string& way){
    const uint8_t ignored = ram(wJoyIgnore);
    ram(wJoyIgnore) = 0xff;
    set_bit(wStatusFlags5, "BIT_SCRIPTED_MOVEMENT_STATE");
    for (const char one : way){
        walk_step(0, ' ', one, 8);
    }
    set_bit(wStatusFlags5, "BIT_SCRIPTED_MOVEMENT_STATE", false);
    ram(wJoyIgnore) = ignored;
}
//  The list is read from its end.
void Game::simulate(const std::string& way){
    int count = 0;
    for (size_t c = way.size(); c > 0; c--){
        const char one = way[c - 1];
        ram(wSimulatedJoypadStatesEnd + count++) = (uint8_t)(
            one == 'D' ? KEY_DOWN : one == 'U' ? KEY_UP : one == 'L' ? KEY_LEFT : one == 'R' ? KEY_RIGHT : 0
        );
    }
    ram(wSimulatedJoypadStatesIndex) = (uint8_t)count;
    ram(wOverrideSimulatedJoypadStatesMask) = 0;
    set_bit(wStatusFlags5, "BIT_SCRIPTED_MOVEMENT_STATE");
    m_script_walks = true;
}
std::string Game::way_to(Spot from, Spot to, bool aside_first){
    const std::string down((size_t)abs(to.y - from.y), to.y > from.y ? 'D' : 'U');
    const std::string aside((size_t)abs(to.x - from.x), to.x > from.x ? 'R' : 'L');
    return aside_first ? aside + down : down + aside;
}


// ---------------------------------------------------------------------------
//  Who and what is there
// ---------------------------------------------------------------------------

void Game::toggle(const char* object, bool is_shown){
    const int number = c(object);
    uint8_t& eight = ram(wToggleableObjectFlags + number / 8);
    const uint8_t mask = (uint8_t)(1 << (number % 8));
    if (((eight & mask) == 0) != is_shown){
        eight ^= mask;
        note(std::string(is_shown ? "Comes: " : "Goes: ") + object);
    }
    update_people();
}
bool Game::shown(const char* object) const{
    const int number = c(object);
    return ((ram(wToggleableObjectFlags + number / 8) >> (number % 8)) & 1) == 0;
}
int Game::coords(const char* label, Spot place) const{
    const Label list = m_source.label(label);
    for (int at = 0, number = 1; m_source.rom(list, at) != 0xff; at += 2, number++){
        if (m_source.rom(list, at) == place.y && m_source.rom(list, at + 1) == place.x){
            return number;
        }
    }
    return 0;
}
bool Game::just_loaded(){
    const bool is = bit(wCurrentMapScriptFlags, "BIT_CUR_MAP_LOADED_1");
    set_bit(wCurrentMapScriptFlags, "BIT_CUR_MAP_LOADED_1", false);
    return is;
}
bool Game::just_loaded_again(){
    const bool is = bit(wCurrentMapScriptFlags, "BIT_CUR_MAP_LOADED_2");
    set_bit(wCurrentMapScriptFlags, "BIT_CUR_MAP_LOADED_2", false);
    return is;
}
void Game::on_map_script(const char* map, Handler what){ m_map_scripts[c(map)] = std::move(what); }

void Game::warp_to(const char* map, int warp){
    ram(hWarpDestinationMap) = (uint8_t)c(map);
    ram(wDestinationWarpID) = (uint8_t)warp;
    set_bit(wStatusFlags3, "BIT_WARP_FROM_CUR_SCRIPT");
}
//  Through a hole, to the place "number" of the list of such places.
void Game::drop_to(const char* map, int number){
    ram(wDungeonWarpDestinationMap) = (uint8_t)c(map);
    ram(wWhichDungeonWarp) = (uint8_t)number;
    set_bit(wStatusFlags3, "BIT_ON_DUNGEON_WARP");
    set_bit(wStatusFlags6, "BIT_DUNGEON_WARP");
}

void Game::pick_up_item(){
    const int number = m_talking;
    const int item = ram(wMapSpriteExtraData + (number - 1) * 2);
    if (!give(item, 1)){
        print("_NoMoreRoomForItemText");
        return;
    }
    for (int at = wToggleableObjectList; ram(at) != 0xff; at += 2){
        if (ram(at) == number){
            const int flag = ram(at + 1);
            ram(wToggleableObjectFlags + flag / 8) |= (uint8_t)(1 << (flag % 8));
        }
    }
    print("_FoundItemText");
    delay(60);
}
//  Lies somewhere without being seen. Which one: by its place in a list.
void Game::hidden_item(){
    const int item = ram(wHiddenEventFunctionArgument);
    const Label list = m_source.label("HiddenItemCoords");
    for (int number = 0; m_source.rom(list, number * 3) != 0xff; number++){
        if (m_source.rom(list, number * 3) != ram(wCurMap) || m_source.rom(list, number * 3 + 1) != ram(wHiddenEventY) ||
            m_source.rom(list, number * 3 + 2) != ram(wHiddenEventX)
        ){
            continue;
        }
        uint8_t& eight = ram(wObtainedHiddenItemsFlags + number / 8);
        if ((eight >> (number % 8)) & 1){
            return;
        }
        set_buffer(wNameBuffer, item_name(item));
        set_buffer(wStringBuffer, item_name(item));
        say([&]{
            print("_FoundHiddenItemText");
            if (give(item, 1)){
                eight |= (uint8_t)(1 << (number % 8));
                delay(60);
            }else{
                print("_HiddenItemBagFullText");
            }
        });
        return;
    }
}
void Game::hidden_coins(){
    if (!has("COIN_CASE")){
        return;
    }
    const Label list = m_source.label("HiddenCoinCoords");
    for (int number = 0; m_source.rom(list, number * 3) != 0xff; number++){
        if (m_source.rom(list, number * 3 + 1) == ram(wHiddenEventY) && m_source.rom(list, number * 3 + 2) == ram(wHiddenEventX)){
            uint8_t& eight = ram(wObtainedHiddenCoinsFlags + number / 8);
            if (!((eight >> (number % 8)) & 1)){
                eight |= (uint8_t)(1 << (number % 8));
                say("_FoundHiddenCoinsText");
            }
            return;
        }
    }
}


// ---------------------------------------------------------------------------
//  Trainers
// ---------------------------------------------------------------------------

int Game::header_event(Label header) const{
    return (m_source.rom16(header, 2) - wEventFlags) * 8 + m_source.rom(header);
}
bool Game::trainer_in_sight(int header, int number){
    if (ram(person_address(number, 2)) == 0xff || (ram(person_address(number, 1)) & 0x7f) == 3){
        return false;
    }
    const Spot there = person_at(number);
    const int dx = ram(wXCoord) - there.x;
    const int dy = ram(wYCoord) - there.y;
    const int most = header >> 4;
    //  He has to look at the player, along one line.
    switch (ram(person_address(number, 9))){
    case FACE_DOWN: return dx == 0 && dy > 0 && dy <= most;
    case FACE_UP: return dx == 0 && dy < 0 && -dy <= most;
    case FACE_LEFT: return dy == 0 && dx < 0 && -dx <= most;
    default: return dy == 0 && dx > 0 && dx <= most;
    }
}
void Game::trainers(const char* headers){
    if (controlled() || bit(wStatusFlags4, "BIT_NO_BATTLES") || bit(wMovementFlags, "BIT_LEDGE_OR_FISHING")){
        return;
    }
    Label header = m_source.label(headers);
    for (; m_source.rom(header) != 0xff; header.address += 12){
        const int number = header_event(header);
        const int person = m_source.rom(header);
        if ((ram(wEventFlags + number / 8) >> (number % 8)) & 1){
            continue;
        }
        if (trainer_in_sight(m_source.rom(header, 1), person)){
            trainer_fight(header, person, true);
            return;
        }
    }
}
//  He comes (when he has seen the player), speaks and fights.
void Game::trainer_fight(Label header, int person, bool seen){
    const Label before{header.bank, m_source.rom16(header, 4)};
    set_bit(wStatusFlags7, "BIT_TRAINER_BATTLE");
    if (seen){
        set_bit(wMiscFlags, "BIT_SEEN_BY_TRAINER");
        ram(wJoyIgnore) = 0xff;
        ram(wWalkBikeSurfState) = (uint8_t)(ram(wWalkBikeSurfState) == 1 ? 0 : ram(wWalkBikeSurfState));
        maps_frames(60);
        const Spot there = person_at(person);
        std::string way = way_to(there, here());
        if (!way.empty()){
            way.pop_back();
        }
        person_walks(person, way);
        set_bit(wMiscFlags, "BIT_SEEN_BY_TRAINER", false);
        ram(wJoyIgnore) = 0;
        say([&]{ print_text(before); });
    }
    const int opponent = ram(wMapSpriteExtraData + (person - 1) * 2);
    const int number = ram(wMapSpriteExtraData + (person - 1) * 2 + 1);
    m_end_text = m_source.name_at(header.bank, m_source.rom16(header, 8));
    fight_with(opponent, number, false);
    change_event(header_event(header), true);
    if (opponent < c("OPP_ID_OFFSET")){
        //  A Pokemon that stood there is gone.
        for (int at = wToggleableObjectList; ram(at) != 0xff; at += 2){
            if (ram(at) == person){
                const int flag = ram(at + 1);
                ram(wToggleableObjectFlags + flag / 8) |= (uint8_t)(1 << (flag % 8));
            }
        }
        update_people();
    }
    const auto after = m_beaten.find(ram(wCurMap));
    if (after != m_beaten.end()){
        after->second();
    }
}
void Game::talk_to_trainer(Label header){
    const int number = header_event(header);
    if ((ram(wEventFlags + number / 8) >> (number % 8)) & 1){
        print_text(Label{header.bank, m_source.rom16(header, 6)});
        return;
    }
    print_text(Label{header.bank, m_source.rom16(header, 4)});
    const int person = m_talking ? m_talking : m_source.rom(header);
    then([this, header, person]{ trainer_fight(header, person, false); });
}

bool Game::fight(const char* trainer_class, int number, const char* lost_text, bool may_lose){
    m_end_text = lost_text ? lost_text : "";
    return fight_with(c(trainer_class), number, may_lose);
}
bool Game::fight_person(int person, const char* lost_text){
    m_end_text = lost_text;
    const int extra = wMapSpriteExtraData + (person - 1) * 2;
    return fight_with(ram(extra), ram(extra + 1), false);
}
bool Game::fight_with(int opponent, int number, bool may_lose){
    //  Every script that begins a battle gives the buttons back first.
    ram(wJoyIgnore) = 0;
    ram(hJoyHeld) = 0;
    ram(wCurOpponent) = (uint8_t)opponent;
    ram(wEngagedTrainerClass) = (uint8_t)opponent;
    ram(wEngagedTrainerSet) = (uint8_t)number;
    const int offset = c("OPP_ID_OFFSET");
    Outcome outcome;
    if (opponent > offset){
        ram(wTrainerNo) = (uint8_t)number;
        outcome = battle(true);
    }else{
        ram(wEnemyMonSpecies2) = (uint8_t)opponent;
        ram(wCurEnemyLevel) = (uint8_t)number;
        outcome = battle(false);
    }
    m_end_text.clear();
    ram(wGymLeaderNo) = 0;
    if (outcome == BATTLE_LOST && may_lose){
        heal();
    }
    battle_occurred();
    return outcome != BATTLE_LOST;
}


// ---------------------------------------------------------------------------
//  Presents
// ---------------------------------------------------------------------------

//  With the questions; false: neither the team nor the box has room.
bool Game::give_mon(int species, int level){
    const int dvs = random() * 256 + random();
    set_buffer(wNameBuffer, species_name(species));
    ram(wCurPartySpecies) = (uint8_t)species;
    ram(wCurEnemyLevel) = (uint8_t)level;
    if (ram(wPartyCount) >= 6){
        if (!add_to_box(species, level, dvs)){
            print("_BoxIsFullText");
            return false;
        }
        print("_GotMonText");
        print("_SentToBoxText");
        return true;
    }
    print("_GotMonText");
    add_to_team(species, level, dvs);
    print("_DoYouWantToNicknameText");
    if (yes()){
        name_screen(wPartyMonNicks + (ram(wPartyCount) - 1) * 11, "NICKNAME?");
    }
    return true;
}


// ---------------------------------------------------------------------------
//  Pokemon Centers, shops, machines
// ---------------------------------------------------------------------------

void Game::heal(){
    for (int index = 0; index < ram(wPartyCount); index++){
        const int at = member(index);
        ram(at + 4) = 0;
        for (int slot = 0; slot < 4; slot++){
            const int move = ram(at + 8 + slot);
            if (move){
                uint8_t& pp = ram(at + 0x1d + slot);
                pp = (uint8_t)((pp & 0xc0) | max_pp(move, pp >> 6));
            }
        }
        set_big(at + 1, big(at + 0x22));
    }
}
void Game::nurse(){
    print("_PokemonCenterWelcomeText");
    const bool known = bit(wStatusFlags4, "BIT_USED_POKECENTER");
    set_bit(wStatusFlags4, "BIT_USED_POKECENTER");
    if (!known){
        print("_ShallWeHealYourPokemonText");
    }
    if (two_options(11, 6, "HEAL", "CANCEL", 7, true)){
        const Label rests = m_source.label("SafariZoneRestHouses");
        bool rest = false;
        for (int c = 0; m_source.rom(rests, c) != 0xff; c++){
            rest |= m_source.rom(rests, c) == ram(wCurMap);
        }
        if (!rest){
            ram(wLastBlackoutMap) = ram(wLastMap);
        }
        print("_NeedYourPokemonText");
        delay(3);
        heal();
        delay(150 + 30 * ram(wPartyCount));
        note("Healed");
        delay(20);
        print("_PokemonFightingFitText");
        delay(20);
    }
    print("_PokemonCenterFarewellText");
}

int Game::money() const{
    int have = 0;
    for (int b = 0; b < 3; b++){
        have = have * 100 + (ram(wPlayerMoney + b) >> 4) * 10 + (ram(wPlayerMoney + b) & 0x0f);
    }
    return have;
}
void Game::set_money(int amount){
    amount = std::max(0, std::min(999999, amount));
    for (int b = 2; b >= 0; b--){
        ram(wPlayerMoney + b) = (uint8_t)((amount / 10 % 10) << 4 | amount % 10);
        amount /= 100;
    }
}
bool Game::pay(int amount){
    if (money() < amount){
        return false;
    }
    set_money(money() - amount);
    return true;
}

namespace{

//  What a text calls hMoney: three bytes with two digits each.
void put_price(uint8_t* to, int amount){
    for (int b = 2; b >= 0; b--){
        to[b] = (uint8_t)((amount / 10 % 10) << 4 | amount % 10);
        amount /= 100;
    }
}

}

void Game::shop(int address, int bank){
    //  The list goes into the memory: the number, the things, the end.
    const int count = m_source.rom(bank, address + 1);
    ram(wItemList) = (uint8_t)count;
    for (int c = 0; c <= count; c++){
        ram(wItemList + 1 + c) = m_source.rom(bank, address + 2 + c);
    }
    print("_PokemartGreetingText");
    m_text_delay = true;
    for (;;){
        money_box();
        ram(wListScrollOffset) = 0;
        const Tiles before = screen_tiles();
        frame_box(0, 0, 10, 6);
        write(2, 1, "BUY");
        write(2, 3, "SELL");
        write(2, 5, "QUIT");
        menu_at(1, 1, 2, 0, KEY_A | KEY_B);
        const int keys = menu();
        const int chosen = ram(wCurrentMenuItem);
        if ((keys & KEY_B) || chosen == 2){
            break;
        }
        tile(1, 1 + chosen * 2, 0xec);
        if (chosen == 0){
            print("_PokemartBuyingGreetingText");
            const Tiles shown_now = screen_tiles();
            const char* last = nullptr;
            for (;;){
                show_tiles(shown_now);
                money_box();
                int scroll = 0;
                if (list_menu(wItemList, LIST_PRICED, true, &scroll) < 0){
                    break;
                }
                const int item = ram(wCurListMenuItem);
                const int price = price_of(item);
                if (!ask_quantity(true, 99, price)){
                    continue;
                }
                const int wanted = ram(wItemQuantity);
                set_buffer(wStringBuffer, item_name(item));
                put_price(m_ram.data() + hMoney, wanted * price);
                print("_PokemartTellBuyPriceText");
                if (!yes()){
                    continue;
                }
                if (money() < wanted * price){
                    last = "_PokemartNotEnoughMoneyText";
                    break;
                }
                if (!give(item, wanted)){
                    last = "_PokemartItemBagFullText";
                    break;
                }
                set_money(money() - wanted * price);
                money_box();
                delay(60);
                print("_PokemartBoughtItemText");
            }
            if (last){
                print(last);
            }
        }else{
            if (!ram(wNumBagItems)){
                print("_PokemartItemBagEmptyText");
            }else{
                print("_PokemonSellingGreetingText");
                const Tiles shown_now = screen_tiles();
                for (;;){
                    show_tiles(shown_now);
                    money_box();
                    const int place = list_menu(wNumBagItems, LIST_ITEMS, false);
                    if (place < 0){
                        break;
                    }
                    const int item = ram(wCurListMenuItem);
                    if (is_key_item(item)){
                        print("_PokemartUnsellableItemText");
                        break;
                    }
                    const int price = price_of(item) / 2;
                    if (!ask_quantity(true, ram(wBagItems + place * 2 + 1), price)){
                        continue;
                    }
                    const int wanted = ram(wItemQuantity);
                    put_price(m_ram.data() + hMoney, wanted * price);
                    print("_PokemartTellSellPriceText");
                    if (!yes()){
                        continue;
                    }
                    set_money(money() + wanted * price);
                    money_box();
                    take_at(wNumBagItems, place, wanted);
                }
            }
        }
        show_tiles(before);
        money_box();
        print("_PokemartAnythingElseText");
    }
    print("_PokemartThankYouText");
}

void Game::vending_machine(){
    print("_VendingMachineText1");
    money_box();
    frame_box(0, 3, 13, 12);
    const Label prices = m_source.label("VendingPrices");
    for (int c = 0; c < 3; c++){
        write(2, 5 + c * 2, item_name(m_source.rom(prices, c * 4)));
        write(10, 6 + c * 2, std::to_string((m_source.rom(prices, c * 4 + 2) >> 4) * 1000 + (m_source.rom(prices, c * 4 + 2) & 15) * 100 + (m_source.rom(prices, c * 4 + 3) >> 4) * 10));
        tile(9, 6 + c * 2, 0xf0);
    }
    write(2, 11, "CANCEL");
    menu_at(1, 5, 3, 0, KEY_A | KEY_B);
    const int keys = menu();
    const int chosen = ram(wCurrentMenuItem);
    if ((keys & KEY_B) || chosen == 3){
        print("_VendingMachineText7");
        return;
    }
    if (money() < 200){
        print("_VendingMachineText4");
        return;
    }
    const int price = (m_source.rom(prices, chosen * 4 + 2) >> 4) * 1000 + (m_source.rom(prices, chosen * 4 + 2) & 15) * 100 +
        (m_source.rom(prices, chosen * 4 + 3) >> 4) * 10;
    if (!give(m_source.rom(prices, chosen * 4), 1)){
        print("_VendingMachineText6");
        return;
    }
    delay(120);
    print("_VendingMachineText5");
    set_money(money() - price);
    money_box();
}

//  The floors of an elevator: the doors lead to the chosen one from then on.
void Game::elevator_list(std::initializer_list<const char*> floors, const char* warps){
    int count = 0;
    for (const char* const floor : floors){
        ram(wItemList + 1 + count++) = (uint8_t)c(floor);
    }
    ram(wItemList) = (uint8_t)count;
    ram(wItemList + 1 + count) = 0xff;
    const Label list = m_source.label(warps);
    for (int b = 0; b < count * 2; b++){
        ram(wElevatorWarpMaps + b) = m_source.rom(list, b);
    }
    print("_WhichFloorText");
    const int chosen = list_menu(wItemList, LIST_SPECIAL, false);
    if (chosen < 0){
        return;
    }
    set_bit(wCurrentMapScriptFlags, "BIT_CUR_MAP_USED_ELEVATOR");
    for (int warp = 0; warp < 2; warp++){
        ram(wWarpEntries + warp * 4 + 2) = ram(wElevatorWarpMaps + chosen * 2);
        ram(wWarpEntries + warp * 4 + 3) = ram(wElevatorWarpMaps + chosen * 2 + 1);
    }
}


}
}
