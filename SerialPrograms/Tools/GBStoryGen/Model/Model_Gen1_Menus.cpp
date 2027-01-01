/*  Game Boy Story Generator: the model of Pokemon Red, Blue and Yellow
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  START and what lies behind it: the team with its moves for the map, the bag
 *  and what the things in it do, TMs and HMs.
 *
 */

#include <algorithm>
#include "Model_Gen1.h"

namespace GBStoryGen{
namespace Gen1{


namespace{

const uint8_t LEFT_CURSOR = 0xec;

}


// ---------------------------------------------------------------------------
//  START
// ---------------------------------------------------------------------------

void Game::start_menu(){
    show_map();
    const Tiles map = screen_tiles();
    for (;;){
        show_tiles(map);
        const bool with_dex = event("EVENT_GOT_POKEDEX");
        if (event("EVENT_IN_SAFARI_ZONE")){
            frame_box(0, 0, 8, 4);
            write_number(1, 1, big(wSafariSteps), 3);
            write(4, 1, "/500");
            write(1, 3, "BALL");
            write_number(6, 3, ram(wNumSafariBalls), 2);
        }
        frame_box(10, 0, 19, with_dex ? 15 : 13);
        int y = 2;
        if (with_dex){
            write(12, y, "POKeDEX");
            y += 2;
        }
        write(12, y, "POKeMON");
        write(12, y + 2, "ITEM");
        write_name(12, y + 4, wPlayerName);
        write(12, y + 6, "SAVE");
        write(12, y + 8, "OPTION");
        write(12, y + 10, "EXIT");
        const int last = with_dex ? 6 : 5;
        menu_at(11, 2, last, std::min<int>(ram(wBattleAndStartSavedMenuItem), last), KEY_A | KEY_B | KEY_START);
        ram(wMenuWrappingEnabled) = 1;
        const int keys = menu();
        ram(wBattleAndStartSavedMenuItem) = ram(wCurrentMenuItem);
        if (keys & (KEY_B | KEY_START)){
            break;
        }
        tile(11, 2 + ram(wCurrentMenuItem) * 2, LEFT_CURSOR);
        const int chosen = ram(wCurrentMenuItem) + (with_dex ? 0 : 1);
        m_close_start = false;
        switch (chosen){
        case 0:
            //  (The pages of the POKeDEX are not in the model: B leaves them.)
            clear(0, 0, 19, 17);
            write(1, 1, "CONTENTS");
            delay(20);
            wait_for_button();
            break;
        case 1:
            start_team();
            break;
        case 2:
            start_bag();
            break;
        case 3:
            clear(0, 0, 19, 17);
            write(1, 2, "NAME/");
            write_name(6, 2, wPlayerName);
            write(1, 4, "MONEY/");
            write_money(7, 4, money());
            write(1, 6, "TIME/");
            delay(30);
            wait_for_button();
            break;
        case 4:
            show_tiles(map);
            save_menu();
            m_close_start = true;
            break;
        case 5:
            clear(0, 0, 19, 17);
            options();
            break;
        default:
            m_close_start = true;
            break;
        }
        if (m_close_start){
            break;
        }
        delay(6);
    }
    show_tiles(map);
    close_text(false);
}


// ---------------------------------------------------------------------------
//  The team
// ---------------------------------------------------------------------------

void Game::draw_party(int machine_item){
    clear(0, 0, 19, 17);
    for (int index = 0; index < ram(wPartyCount); index++){
        const int at = member(index);
        const int y = index * 2;
        write_name(3, y, wPartyMonNicks + index * 11);
        if (ram(wMenuItemToSwap) == index + 1){
            tile(0, y + 1, LEFT_CURSOR);
        }
        const int level = ram(at + 0x21);
        if (level < 100){
            tile(13, y, 0x6e);              //  ":L"
            write_number(14, y, level, 2, false, true);
        }else{
            write_number(13, y, level, 3);
        }
        if (machine_item){
            bool able = false;
            if (machine_item < c("HM01")){
                //  A stone
                able = stone_evolves(machine_item, -1 - index);
            }else{
                able = learns_machine(ram(at), machine_item);
            }
            write(12, y + 1, able ? "ABLE" : "NOT ABLE");
            continue;
        }
        const int hp = big(at + 1);
        const uint8_t status = ram(at + 4);
        write(17, y, hp == 0 ? "FNT" : status & 7 ? "SLP" : status & 8 ? "PSN" : status & 0x10 ? "BRN" :
            status & 0x20 ? "FRZ" : status & 0x40 ? "PAR" : "");
        tile(4, y + 1, 0x71);
        tile(5, y + 1, 0x62);
        for (int c = 0; c < 6; c++){
            tile(6 + c, y + 1, (uint8_t)(hp * 6 > c * big(at + 0x22) ? 0x6b : 0x63));
        }
        tile(12, y + 1, 0x6c);
        write_number(13, y + 1, hp, 3);
        write(16, y + 1, "/");
        write_number(17, y + 1, big(at + 0x22), 3);
    }
}

int Game::party_menu(const char* under, int machine_item, bool may_cancel){
    ram(hWY) = 0;
    delay(8);
    draw_party(machine_item);
    m_text_delay = false;
    print(under);
    m_text_delay = true;
    const int count = ram(wPartyCount);
    for (;;){
        menu_at(0, 1, count - 1, std::min<int>(ram(wPartyAndBillsPCSavedMenuItem), count - 1), KEY_A | KEY_B);
        ram(wMenuWrappingEnabled) = 1;
        const int keys = menu();
        tile(0, 1 + ram(wCurrentMenuItem) * 2, LEFT_CURSOR);
        ram(wPartyAndBillsPCSavedMenuItem) = ram(wCurrentMenuItem);
        if (keys & KEY_B){
            if (!may_cancel){
                continue;
            }
            return -1;
        }
        ram(wWhichPokemon) = ram(wCurrentMenuItem);
        ram(wCurPartySpecies) = ram(member(ram(wCurrentMenuItem)));
        return ram(wCurrentMenuItem);
    }
}

void Game::status_screen(int index){
    const int at = member(index);
    clear(0, 0, 19, 17);
    delay(20);
    write_name(9, 1, wPartyMonNicks + index * 11);
    tile(14, 2, 0x6e);
    write_number(15, 2, ram(at + 0x21), 3, false, true);
    write(9, 6, "STATUS/OK");
    write_number(12, 4, big(at + 1), 3);
    write(15, 4, "/");
    write_number(16, 4, big(at + 0x22), 3);
    wait_for_button();
    delay(10);
    frame_box(0, 8, 19, 17);
    for (int slot = 0; slot < 4; slot++){
        const int move = ram(at + 8 + slot);
        write(2, 9 + slot * 2, move ? move_name(move) : "-");
        if (move){
            write(11, 10 + slot * 2, "PP");
            write_number(14, 10 + slot * 2, ram(at + 0x1d + slot) & 0x3f, 2);
        }
    }
    wait_for_button();
}

void Game::switch_members(int first){
    ram(wMenuItemToSwap) = (uint8_t)(first + 1);
    const int second = party_menu("_PartyMenuSwapMonText");
    ram(wMenuItemToSwap) = 0;
    if (second < 0 || second == first){
        return;
    }
    for (int c = 0; c < 0x2c; c++){
        std::swap(ram(member(first) + c), ram(member(second) + c));
    }
    for (int c = 0; c < 11; c++){
        std::swap(ram(wPartyMonNicks + first * 11 + c), ram(wPartyMonNicks + second * 11 + c));
        std::swap(ram(wPartyMonOT + first * 11 + c), ram(wPartyMonOT + second * 11 + c));
    }
    std::swap(ram(wPartySpecies + first), ram(wPartySpecies + second));
    delay(20);
}

void Game::start_team(){
    if (!ram(wPartyCount)){
        return;
    }
    ram(wMenuItemToSwap) = 0;
    for (;;){
        const int index = party_menu("_PartyMenuNormalText");
        if (index < 0){
            return;
        }
        const Tiles before = screen_tiles();
        //  Its moves for the map, then STATS, SWITCH, CANCEL.
        const Label table = m_source.label("FieldMoveDisplayData");
        std::vector<int> moves;
        int left = 12;
        for (int slot = 0; slot < 4; slot++){
            const int move = ram(member(index) + 8 + slot);
            for (int at = 0; move && m_source.rom(table, at) != 0xff; at += 3){
                if (m_source.rom(table, at) == move){
                    moves.push_back(move);
                    left = std::min<int>(left, m_source.rom(table, at + 2));
                }
            }
        }
        const int count = (int)moves.size();
        frame_box(left - 1, 11 - count * 2 - (count ? 1 : 0), 19, 17);
        for (int m = 0; m < count; m++){
            write(left + 1, 12 - (count - m) * 2, move_name(moves[(size_t)m]));
        }
        write(left + 1, 12, "STATS");
        write(left + 1, 14, "SWITCH");
        write(left + 1, 16, "CANCEL");
        menu_at(left, 12 - count * 2, count + 2, 0, KEY_A | KEY_B);
        const int keys = menu();
        const int chosen = ram(wCurrentMenuItem);
        show_tiles(before);
        if (keys & KEY_B){
            continue;
        }
        if (chosen == count + 2){
            return;
        }
        if (chosen == count + 1){
            if (ram(wPartyCount) > 1){
                switch_members(index);
            }
            continue;
        }
        if (chosen == count){
            status_screen(index);
            continue;
        }
        ram(wWhichPokemon) = (uint8_t)index;
        if (field_move(index, moves[(size_t)chosen])){
            m_close_start = true;
            return;
        }
    }
}

//  True: back to the map.
bool Game::field_move(int index, int move){
    copy_name(wNameBuffer, {}, 1);
    for (int l = 0; l < 11; l++){
        ram(wNameBuffer + l) = ram(wPartyMonNicks + index * 11 + l);
        ram(wStringBuffer + l) = ram(wNameBuffer + l);
    }
    const auto has_badge = [&](const char* badge){
        if (bit(wObtainedBadges, badge)){
            return true;
        }
        print("_NewBadgeRequiredText");
        return false;
    };
    const bool outside = ram(wCurMapTileset) == c("OVERWORLD") || ram(wCurMapTileset) == c("PLATEAU");
    if (move == c("FLY")){
        if (!has_badge("BIT_THUNDERBADGE")){
            return false;
        }
        if (!outside){
            print("_CannotFlyHereText");
            return false;
        }
        fly_menu();
        return bit(wStatusFlags6, "BIT_FLY_WARP");
    }
    if (move == c("CUT")){
        if (!has_badge("BIT_CASCADEBADGE")){
            return false;
        }
        use_cut();
        return ram(wActionResultOrTookBattleTurn) != 0;
    }
    if (move == c("SURF")){
        return has_badge("BIT_SOULBADGE") && use_surf();
    }
    if (move == c("STRENGTH")){
        if (!has_badge("BIT_RAINBOWBADGE")){
            return false;
        }
        set_bit(wStatusFlags1, "BIT_STRENGTH_ACTIVE");
        note("Strength");
        print("_UsedStrengthText");
        delay(40);
        print("_CanMoveBouldersText");
        return true;
    }
    if (move == c("FLASH")){
        if (!has_badge("BIT_BOULDERBADGE")){
            return false;
        }
        ram(wMapPalOffset) = 0;
        note("Flash");
        print("_FlashLightsAreaText");
        return true;
    }
    if (move == c("DIG")){
        return use_item(c("ESCAPE_ROPE"), -1) == Used::LEAVES;
    }
    if (move == c("TELEPORT")){
        if (!outside){
            print("_CannotUseTeleportNowText");
            return false;
        }
        print("_WarpToLastPokemonCenterText");
        ram(wCurMap) = ram(wLastBlackoutMap);
        special_warp();
        set_bit(wStatusFlags6, "BIT_FLY_WARP");
        return true;
    }
    if (move == c("SOFTBOILED")){
        const int own = member(index);
        const int fifth = big(own + 0x22) / 5;
        if (big(own + 1) <= fifth){
            print("_NotHealthyEnoughText");
            return false;
        }
        const int other = party_menu("_PartyMenuItemUseText");
        if (other >= 0 && other != index && big(member(other) + 1) && big(member(other) + 1) < big(member(other) + 0x22)){
            set_big(own + 1, big(own + 1) - fifth);
            set_big(member(other) + 1, std::min(big(member(other) + 0x22), big(member(other) + 1) + fifth));
        }
    }
    return false;
}

//  "To" and the name of a town, with the map below it.
void Game::fly_menu(){
    std::vector<int> towns;
    for (int town = 0; town < 11; town++){
        if ((ram(wTownVisitedFlag + town / 8) >> (town % 8)) & 1){
            towns.push_back(town);
        }
    }
    const Tiles before = screen_tiles();
    clear(0, 0, 19, 17);
    delay(20);
    for (int y = 1; y < 18; y++){
        for (int x = 0; x < 20; x++){
            tile(x, y, 0x60);
        }
    }
    size_t at = 0;
    const Label names = m_source.label("ExternalMapEntries");
    for (;;){
        clear(0, 0, 19, 0);
        write(0, 0, "To");
        int from = towns.empty() ? 0 : m_source.rom16(names, towns[at] * 3 + 1);
        for (int x = 3; !towns.empty() && m_source.rom(names.bank, from) != 0x50 && x < 18; x++, from++){
            tile(x, 0, m_source.rom(names.bank, from));
        }
        tile(18, 0, 0xed);                  //  An arrow up and one down
        tile(19, 0, 0xee);
        delay(15);
        do{
            frame();
            joypad_slowly();
        }while (!(ram(hJoy5) & (KEY_A | KEY_B | KEY_UP | KEY_DOWN)));
        const uint8_t keys = ram(hJoy5);
        if (keys & KEY_A){
            if (!towns.empty()){
                ram(wDestinationMap) = (uint8_t)towns[at];
                ram(wCurMap) = (uint8_t)towns[at];
                note("Flies");
                special_warp();
                set_bit(wStatusFlags6, "BIT_FLY_WARP");
                set_bit(wStatusFlags7, "BIT_USED_FLY");
            }
            break;
        }
        if (keys & KEY_B){
            break;
        }
        const size_t count = std::max<size_t>(1, towns.size());
        at = keys & KEY_UP ? (at + 1) % count : (at + count - 1) % count;
    }
    delay(10);
    show_tiles(before);
}

void Game::use_cut(){
    ram(wActionResultOrTookBattleTurn) = 0;
    const Spot ahead = in_front();
    const int next = tile_in_map(ahead.x, ahead.y);
    const bool can = ram(wCurMapTileset) == 0 ? next == 0x3d || next == 0x52 : ram(wCurMapTileset) == c("GYM") && next == 0x50;
    if (!can){
        print("_NothingToCutText");
        return;
    }
    ram(wCutTile) = (uint8_t)next;
    ram(wActionResultOrTookBattleTurn) = 1;
    show_map();
    delay(6);
    print("_UsedCutText");
    const int block = block_at(ahead.x, ahead.y);
    const Label swaps = m_source.label("CutTreeBlockSwaps");
    for (int at = 0; m_source.rom(swaps, at) != 0xff; at += 2){
        if (m_source.rom(swaps, at) == block){
            replace_block(ahead.x >> 1, ahead.y >> 1, m_source.rom(swaps, at + 1));
            note("Cut at (" + std::to_string(ahead.x) + ", " + std::to_string(ahead.y) + ")");
            break;
        }
    }
    delay(50);
}

bool Game::use_surf(){
    if (bit(wStatusFlags6, "BIT_ALWAYS_ON_BIKE")){
        print("_CyclingIsFunText");
        return false;
    }
    if (on_map("SEAFOAM_ISLANDS_B4F") &&
        !(event("EVENT_SEAFOAM4_BOULDER1_DOWN_HOLE") && event("EVENT_SEAFOAM4_BOULDER2_DOWN_HOLE")) &&
        coords("SeafoamIslandsB4FStairsCoords")
    ){
        print("_CurrentTooFastText");
        return false;
    }
    const Spot ahead = in_front();
    const int next = tile_in_map(ahead.x, ahead.y);
    const int standing = tile_in_map(ram(wXCoord), ram(wYCoord));
    const char* const step = facing() == FACE_DOWN ? "D" : facing() == FACE_UP ? "U" : facing() == FACE_LEFT ? "L" : "R";
    if (ram(wWalkBikeSurfState) == 2){
        bool stops = pair_collision("TilePairCollisionsWater", standing, next) || !passable(next);
        for (int number = 1; number <= ram(wNumSprites); number++){
            const Spot there = person_at(number);
            stops |= ram(person_address(number, 2)) != 0xff && there.x == ahead.x && there.y == ahead.y;
        }
        if (stops){
            print("_SurfingNoPlaceToGetOffText");
            return false;
        }
        simulate(step);
        ram(wWalkBikeSurfState) = 0;
        return true;
    }
    const Label tilesets = m_source.label("WaterTilesets");
    bool water = false;
    for (int at = 0; m_source.rom(tilesets, at) != 0xff; at++){
        water |= m_source.rom(tilesets, at) == ram(wCurMapTileset);
    }
    const bool port = ram(wCurMapTileset) == c("SHIP_PORT");
    water &= next == 0x14 || (!port && (next == 0x32 || next == 0x48));
    if (!water || pair_collision("TilePairCollisionsWater", standing, next)){
        print("_NoSurfingHereText");
        return false;
    }
    simulate(step);
    ram(wWalkBikeSurfState) = 2;
    note("Surf");
    print("_SurfingGotOnText");
    return true;
}

bool Game::use_bicycle(){
    if (ram(wWalkBikeSurfState) == 2){
        print("_ItemUseNotTimeText");
        return false;
    }
    if (ram(wWalkBikeSurfState) == 1){
        ram(wWalkBikeSurfState) = 0;
        print("_GotOffBicycleText1");
        print_more("_GotOffBicycleText2");
        return true;
    }
    const Label tilesets = m_source.label("BikeRidingTilesets");
    bool allowed = on_map("ROUTE_23") || on_map("INDIGO_PLATEAU");
    for (int at = 0; m_source.rom(tilesets, at) != 0xff; at++){
        allowed |= m_source.rom(tilesets, at) == ram(wCurMapTileset);
    }
    if (!allowed){
        print("_NoCyclingAllowedHereText");
        return false;
    }
    ram(wWalkBikeSurfState) = 1;
    print("_GotOnBicycleText1");
    print_more("_GotOnBicycleText2");
    return true;
}

//  Something bites or not; then a battle begins once the menus are closed.
bool Game::use_rod(int item){
    const Spot ahead = in_front();
    const int next = tile_in_map(ahead.x, ahead.y);
    if (ram(wWalkBikeSurfState) == 2 || (next != 0x14 && next != 0x48 && next != 0x32)){
        print("_ItemUseNotTimeText");
        return false;
    }
    print("_ItemUseText001");
    delay(80);
    int species = 0;
    int level = 0;
    if (item == c("OLD_ROD")){
        species = c("MAGIKARP");
        level = 5;
    }else if (item == c("GOOD_ROD")){
        if (random() & 1){
            const Label mons = m_source.label("GoodRodMons");
            const int which = random() & 1;
            level = m_source.rom(mons, which * 2);
            species = m_source.rom(mons, which * 2 + 1);
        }
    }else if (random() & 1){
        const Label mons = m_source.label("SuperRodData");
        for (int at = 0; m_source.rom(mons, at) != 0xff; at += 3){
            if (m_source.rom(mons, at) == ram(wCurMap)){
                const int group = m_source.rom16(mons, at + 1);
                const int which = random() % std::max<int>(1, m_source.rom(mons.bank, group));
                level = m_source.rom(mons.bank, group + 1 + which * 2);
                species = m_source.rom(mons.bank, group + 2 + which * 2);
            }
        }
    }
    if (!species){
        print("_NoNibbleText");
        return true;
    }
    print("_ItsABiteText");
    then([this, species, level]{ fight_with(species, level, false); });
    return true;
}


// ---------------------------------------------------------------------------
//  The bag
// ---------------------------------------------------------------------------

void Game::start_bag(){
    if (bit(wStatusFlags4, "BIT_LINK_CONNECTED")){
        return;
    }
    const Tiles before = screen_tiles();
    int scroll = ram(wListScrollOffset);
    int current = ram(wBagSavedMenuItem);
    for (;;){
        show_tiles(before);
        ram(hWY) = 0;
        const int place = list_menu(wNumBagItems, LIST_ITEMS, false, &scroll, &current);
        ram(wBagSavedMenuItem) = (uint8_t)current;
        if (place < 0){
            return;
        }
        const int item = ram(wCurListMenuItem);
        ram(wCurItem) = (uint8_t)item;
        for (int c = 0; c < 4; c++){
            tile(5, 4 + c * 2, c == current ? LEFT_CURSOR : 0x7f);
        }
        const auto in_list = [&](const char* label){
            const Label list = m_source.label(label);
            for (int at = 0; m_source.rom(list, at) != 0xff; at++){
                if (m_source.rom(list, at) == item){
                    return true;
                }
            }
            return false;
        };
        bool toss = false;
        if (item != c("BICYCLE")){
            frame_box(13, 10, 19, 14);
            write(15, 11, "USE");
            write(15, 13, "TOSS");
            menu_at(14, 11, 1, 0, KEY_A | KEY_B);
            const int keys = menu();
            if (keys & KEY_B){
                continue;
            }
            toss = ram(wCurrentMenuItem) == 1;
            tile(14, 11 + ram(wCurrentMenuItem) * 2, LEFT_CURSOR);
        }else if (bit(wStatusFlags6, "BIT_ALWAYS_ON_BIKE")){
            print("_CannotGetOffHereText");
            continue;
        }
        set_buffer(wNameBuffer, item_name(item));
        set_buffer(wStringBuffer, item_name(item));
        if (toss){
            if (is_key_item(item)){
                print("_TooImportantToTossText");
                continue;
            }
            if (!ask_quantity(false, ram(wBagItems + place * 2 + 1), 0)){
                continue;
            }
            const int count = ram(wItemQuantity);
            print("_IsItOKToTossItemText");
            if (yes()){
                take_at(wNumBagItems, place, count);
                print("_ThrewAwayItemText");
            }
            continue;
        }
        const bool closes = item == c("BICYCLE") || in_list("UsableItems_CloseMenu");
        const Used used = use_item(item, place);
        if (used == Used::LEAVES || (closes && used == Used::YES)){
            m_close_start = true;
            return;
        }
    }
}

//  What a thing does. "place": in the bag.
Game::Used Game::use_item(int item, int place){
    const auto name = [&](const char* what){ return item == c(what); };
    const bool battle_on = ram(wIsInBattle) != 0;
    const auto uses_up = [&]{
        if (place >= 0){
            take_at(wNumBagItems, place, 1);
        }
    };
    ram(wCurItem) = (uint8_t)item;
    ram(wActionResultOrTookBattleTurn) = 1;
    if (item >= c("HM01")){
        return battle_on ? (print("_ItemUseNotTimeText"), Used::NO) : use_machine(item);
    }
    if (name("MASTER_BALL") || name("ULTRA_BALL") || name("GREAT_BALL") || name("POKE_BALL") || name("SAFARI_BALL")){
        return use_ball(item);
    }
    if (name("BICYCLE")){
        if (battle_on){
            print("_ItemUseNotTimeText");
            return Used::NO;
        }
        return use_bicycle() ? Used::LEAVES : Used::NO;
    }
    if (name("SURFBOARD")){
        return use_surf() ? Used::LEAVES : Used::NO;
    }
    if (name("REPEL") || name("SUPER_REPEL") || name("MAX_REPEL")){
        if (battle_on){
            print("_ItemUseNotTimeText");
            return Used::NO;
        }
        ram(wRepelRemainingSteps) = (uint8_t)(name("REPEL") ? 100 : name("SUPER_REPEL") ? 200 : 250);
        note("Repel");
        print("_ItemUseText001");
        print_more("_ItemUseText002");
        uses_up();
        delay(20);
        return Used::YES;
    }
    if (name("ESCAPE_ROPE")){
        const Label tilesets = m_source.label("EscapeRopeTilesets");
        bool allowed = false;
        for (int at = 0; m_source.rom(tilesets, at) != 0xff; at++){
            allowed |= m_source.rom(tilesets, at) == ram(wCurMapTileset);
        }
        if (battle_on || on_map("AGATHAS_ROOM") || !allowed){
            print("_ItemUseNotTimeText");
            return Used::NO;
        }
        uses_up();
        reset("EVENT_IN_SAFARI_ZONE");
        ram(wNumSafariBalls) = 0;
        ram(wCurMap) = ram(wLastBlackoutMap);
        special_warp();
        set_bit(wStatusFlags6, "BIT_FLY_WARP");
        delay(30);
        note("Out by a rope");
        return Used::LEAVES;
    }
    if (name("POKE_FLUTE")){
        return use_flute();
    }
    if (name("OLD_ROD") || name("GOOD_ROD") || name("SUPER_ROD")){
        if (battle_on){
            print("_ItemUseNotTimeText");
            return Used::NO;
        }
        return use_rod(item) ? Used::LEAVES : Used::NO;
    }
    if (name("ITEMFINDER")){
        bool there = false;
        const Label list = m_source.label("HiddenItemCoords");
        for (int number = 0; m_source.rom(list, number * 3) != 0xff; number++){
            there |= m_source.rom(list, number * 3) == ram(wCurMap) &&
                !((ram(wObtainedHiddenItemsFlags + number / 8) >> (number % 8)) & 1) &&
                abs(m_source.rom(list, number * 3 + 1) - ram(wYCoord)) <= 4 &&
                abs(m_source.rom(list, number * 3 + 2) - ram(wXCoord)) <= 5;
        }
        print(there ? "_ItemfinderFoundItemText" : "_ItemfinderFoundNothingText");
        return Used::YES;
    }
    if (name("TOWN_MAP")){
        const Tiles before = screen_tiles();
        clear(0, 0, 19, 17);
        delay(20);
        wait_for_button();
        show_tiles(before);
        return Used::YES;
    }
    if (name("COIN_CASE")){
        print("_CoinCaseNumCoinsText");
        return Used::YES;
    }
    if (battle_on && (name("X_ACCURACY") || name("GUARD_SPEC") || name("DIRE_HIT") || name("X_ATTACK") ||
        name("X_DEFEND") || name("X_SPEED") || name("X_SPECIAL") || name("POKE_DOLL"))
    ){
        print("_ItemUseText001");
        print_more("_ItemUseText002");
        uses_up();
        if (name("POKE_DOLL")){
            if (m_battle_kind == 2){
                return Used::NO;
            }
            m_ran = true;
            m_over = true;
            return Used::YES;
        }
        pikachu_feels("PIKAHAPPY_USEDXITEM", ram(wPlayerMonNumber));
        if (name("X_ACCURACY")){
            ram(wPlayerBattleStatus2) |= 1;
        }else if (name("GUARD_SPEC")){
            ram(wPlayerBattleStatus2) |= 2;
        }else if (name("DIRE_HIT")){
            ram(wPlayerBattleStatus2) |= 4;
        }else{
            change_stage(true, item - c("X_ATTACK"), 1, false);
        }
        return Used::YES;
    }
    const Label party = m_source.label("UsableItems_PartyMenu");
    bool medicine = false;
    for (int at = 0; m_source.rom(party, at) != 0xff; at++){
        medicine |= m_source.rom(party, at) == item;
    }
    if (medicine || name("X_ATTACK")){
        const bool stone = name("MOON_STONE") || name("FIRE_STONE") || name("THUNDER_STONE") || name("WATER_STONE") || name("LEAF_STONE");
        if (battle_on && (stone || name("RARE_CANDY") || name("HP_UP") || name("PROTEIN") || name("IRON") ||
            name("CARBOS") || name("CALCIUM") || name("PP_UP"))
        ){
            print("_ItemUseNotTimeText");
            return Used::NO;
        }
        const Tiles before = screen_tiles();
        const int index = party_menu("_PartyMenuItemUseText", stone ? item : 0);
        if (index < 0){
            show_tiles(before);
            return Used::NO;
        }
        ram(wUsedItemOnWhichPokemon) = (uint8_t)index;
        for (int l = 0; l < 11; l++){
            ram(wNameBuffer + l) = ram(wPartyMonNicks + index * 11 + l);
        }
        if (battle_on){
            from_battle_struct();
        }
        if (item <= c("CALCIUM") && !stone){
            pikachu_feels("PIKAHAPPY_USEDITEM", index);
        }
        const bool did = use_on_member(item, index);
        if (did){
            uses_up();
            if (battle_on && index == ram(wPlayerMonNumber)){
                const int at = member(index);
                set_big(wBattleMonHP, big(at + 1));
                ram(wBattleMonStatus) = ram(at + 4);
                for (int slot = 0; slot < 4; slot++){
                    ram(wBattleMonPP + slot) = ram(at + 0x1d + slot);
                }
            }
        }
        show_tiles(before);
        return did ? Used::YES : Used::NO;
    }
    print(name("OAKS_PARCEL") ? "_ItemUseNotYoursToUseText" : "_ItemUseNotTimeText");
    return Used::NO;
}

bool Game::use_on_member(int item, int index){
    const auto name = [&](const char* what){ return item == c(what); };
    const int at = member(index);
    const int species = ram(at);
    int hp = big(at + 1);
    const int most = big(at + 0x22);
    uint8_t& status = ram(at + 4);
    const auto nothing = [&]{
        print("_ItemUseNoEffectText");
        return false;
    };
    const auto says = [&](const char* label){
        delay(10);
        draw_party(0);
        print(label);
        wait_for_button();
        return true;
    };

    if (name("MOON_STONE") || name("FIRE_STONE") || name("THUNDER_STONE") || name("WATER_STONE") || name("LEAF_STONE")){
        if (!stone_evolves(item, index)){
            return nothing();
        }
        return true;
    }
    if (name("RARE_CANDY")){
        const int level = ram(at + 0x21);
        if (level >= 100){
            return nothing();
        }
        ram(at + 0x21) = (uint8_t)(level + 1);
        const int experience = experience_for(species, level + 1);
        ram(at + 0x0e) = (uint8_t)(experience >> 16);
        set_big(at + 0x0f, experience & 0xffff);
        reckon_stats(at, true);
        ram(wCurEnemyLevel) = ram(at + 0x21);
        says("_RareCandyText");
        const int move = move_at_level(species, level + 1);
        if (move){
            learn_move(index, move);
        }
        pikachu_feels("PIKAHAPPY_LEVELUP", index);
        ram(wCanEvolveFlags) = (uint8_t)(1 << index);
        check_evolutions();
        return true;
    }
    if (name("HP_UP") || name("PROTEIN") || name("IRON") || name("CARBOS") || name("CALCIUM")){
        const int stat = item - c("HP_UP");
        uint8_t& high = ram(at + 0x11 + stat * 2);
        if (high >= 100){
            print("_VitaminNoEffectText");
            return false;
        }
        high = (uint8_t)std::min(100, high + 10);
        reckon_stats(at, true);
        set_buffer(wStringBuffer, stat == 0 ? "HEALTH" : stat == 1 ? "ATTACK" : stat == 2 ? "DEFENSE" : stat == 3 ? "SPEED" : "SPECIAL");
        print("_VitaminStatRoseText");
        return true;
    }
    if (name("PP_UP") || name("ETHER") || name("MAX_ETHER") || name("ELIXER") || name("MAX_ELIXER")){
        const bool all = name("ELIXER") || name("MAX_ELIXER");
        int first = 0;
        int last = 3;
        if (!all){
            first = last = which_move(index, name("PP_UP") ? "_RaisePPWhichTechniqueText" : "_RestorePPWhichTechniqueText");
            if (first < 0){
                return false;
            }
        }
        bool did = false;
        for (int slot = first; slot <= last; slot++){
            const int move = ram(at + 8 + slot);
            uint8_t& pp = ram(at + 0x1d + slot);
            if (!move){
                continue;
            }
            if (name("PP_UP")){
                if (pp >> 6 == 3){
                    print("_PPMaxedOutText");
                    return false;
                }
                const int before = max_pp(move, pp >> 6);
                pp = (uint8_t)(pp + 0x40);
                pp = (uint8_t)(pp + max_pp(move, pp >> 6) - before);
                set_buffer(wStringBuffer, move_name(move));
                print("_PPIncreasedText");
                return true;
            }
            const int full = max_pp(move, pp >> 6);
            const int now = pp & 0x3f;
            const int then_pp = name("MAX_ETHER") || name("MAX_ELIXER") ? full : std::min(full, now + 10);
            did |= then_pp > now;
            pp = (uint8_t)((pp & 0xc0) | then_pp);
        }
        if (!did){
            return nothing();
        }
        print("_PPRestoredText");
        return true;
    }

    const bool revives = name("REVIVE") || name("MAX_REVIVE");
    if (revives){
        if (hp){
            return nothing();
        }
        set_big(at + 1, name("REVIVE") ? std::max(1, most / 2) : most);
        status = 0;
        return says("_ReviveText");
    }
    if (hp == 0){
        return nothing();
    }
    struct Cure{
        const char* item;
        int bits;
        const char* text;
    };
    const Cure cures[] = {
        {"ANTIDOTE", 0x08, "_AntidoteText"}, {"BURN_HEAL", 0x10, "_BurnHealText"}, {"ICE_HEAL", 0x20, "_IceHealText"},
        {"AWAKENING", 0x07, "_AwakeningText"}, {"PARLYZ_HEAL", 0x40, "_ParlyzHealText"}, {"FULL_HEAL", 0xff, "_FullHealText"},
    };
    for (const Cure& cure : cures){
        if (name(cure.item)){
            if (!(status & cure.bits)){
                return nothing();
            }
            status = 0;
            reckon_stats(at, true);
            return says(cure.text);
        }
    }
    const int more =
        name("POTION") ? 20 : name("SUPER_POTION") ? 50 : name("HYPER_POTION") ? 200 : name("FRESH_WATER") ? 50 :
        name("SODA_POP") ? 60 : name("LEMONADE") ? 80 : 999;
    if (hp >= most && !(name("FULL_RESTORE") && status)){
        return nothing();
    }
    const int before = hp;
    hp = std::min(most, hp + more);
    set_big(at + 1, hp);
    if (name("FULL_RESTORE")){
        status = 0;
    }
    set_big(wHPBarHPDifference, hp - before);
    delay(std::min(60, (hp - before) * 2));
    return says("_PotionText");
}

Game::Used Game::use_flute(){
    if (ram(wIsInBattle)){
        bool woke = false;
        for (int index = 0; index < ram(wPartyCount); index++){
            uint8_t& status = ram(member(index) + 4);
            woke |= (status & 7) != 0;
            status &= 0xf8;
        }
        for (const int status : {wBattleMonStatus, wEnemyMonStatus}){
            woke |= (ram(status) & 7) != 0;
            ram(status) &= 0xf8;
        }
        print("_ItemUseText001");
        print_more("_ItemUseText002");
        print(woke ? "_FluteWokeUpText" : "_PlayedFluteNoEffectText");
        return Used::YES;
    }
    if (on_map("ROUTE_12") && !event("EVENT_BEAT_ROUTE12_SNORLAX") && coords("Route12SnorlaxFluteCoords")){
        print("_PlayedFluteHadEffectText");
        set("EVENT_FIGHT_ROUTE12_SNORLAX");
        return Used::LEAVES;
    }
    if (on_map("ROUTE_16") && !event("EVENT_BEAT_ROUTE16_SNORLAX") && coords("Route16SnorlaxFluteCoords")){
        print("_PlayedFluteHadEffectText");
        set("EVENT_FIGHT_ROUTE16_SNORLAX");
        return Used::LEAVES;
    }
    print("_PlayedFluteNoEffectText");
    return Used::YES;
}


// ---------------------------------------------------------------------------
//  TMs, HMs and new moves
// ---------------------------------------------------------------------------

Game::Used Game::use_machine(int item){
    const int move = move_of_machine(item);
    const bool forever = item < c("TM01");
    set_buffer(wStringBuffer, move_name(move));
    set_buffer(wNameBuffer, move_name(move));
    ram(wMoveNum) = (uint8_t)move;
    print(forever ? "_BootedUpHMText" : "_BootedUpTMText");
    print("_TeachMachineMoveText");
    if (!yes()){
        ram(wActionResultOrTookBattleTurn) = 2;
        return Used::NO;
    }
    const Tiles before = screen_tiles();
    for (;;){
        const int index = party_menu("_PartyMenuUseTMText", item);
        if (index < 0){
            break;
        }
        for (int l = 0; l < 11; l++){
            ram(wNameBuffer + l) = ram(wPartyMonNicks + index * 11 + l);
        }
        set_buffer(wStringBuffer, move_name(move));
        const int at = member(index);
        if (!learns_machine(ram(at), item)){
            print("_MonCannotLearnMachineMoveText");
            continue;
        }
        bool known = false;
        for (int slot = 0; slot < 4; slot++){
            known |= ram(at + 8 + slot) == move;
        }
        if (known){
            print("_AlreadyKnowsText");
            continue;
        }
        if (learn_move(index, move)){
            pikachu_feels("PIKAHAPPY_USEDTMHM", index);
            if (!forever){
                take(item, 1);
            }
        }
        break;
    }
    show_tiles(before);
    return Used::YES;
}

//  -1: none (B).
int Game::which_move(int index, const char* under){
    print(under);
    const Tiles before = screen_tiles();
    const int at = member(index);
    frame_box(4, 7, 19, 12);
    int count = 0;
    for (; count < 4 && ram(at + 8 + count); count++){
        write(6, 8 + count, move_name(ram(at + 8 + count)));
    }
    ram(hUILayoutFlags) |= 2;
    menu_at(5, 8, count - 1, 0, KEY_A | KEY_B);
    const int keys = menu();
    ram(hUILayoutFlags) &= 0xfd;
    show_tiles(before);
    return keys & KEY_B ? -1 : ram(wCurrentMenuItem);
}

//  True: it knows the move now.
bool Game::learn_move(int index, int move){
    const int at = member(index);
    const auto names = [&]{
        for (int l = 0; l < 11; l++){
            ram(wLearnMoveMonName + l) = ram(wPartyMonNicks + index * 11 + l);
        }
        set_buffer(wStringBuffer, move_name(move));
    };
    for (int slot = 0; slot < 4; slot++){
        if (ram(at + 8 + slot) == move){
            return false;
        }
    }
    const auto put = [&](int slot){
        ram(at + 8 + slot) = (uint8_t)move;
        ram(at + 0x1d + slot) = (uint8_t)max_pp(move, 0);
        if (ram(wIsInBattle) && ram(wPlayerMonNumber) == index){
            ram(wBattleMonMoves + slot) = (uint8_t)move;
            ram(wBattleMonPP + slot) = ram(at + 0x1d + slot);
        }
        note(name_in(wPartyMonNicks + index * 11) + " learned " + move_name(move));
    };
    for (int slot = 0; slot < 4; slot++){
        if (!ram(at + 8 + slot)){
            names();
            put(slot);
            print("_LearnedMove1Text");
            delay(40);
            return true;
        }
    }
    for (;;){
        names();
        print("_TryingToLearnText");
        const Tiles before = screen_tiles();
        if (yes()){
            for (;;){
                show_tiles(before);
                const int slot = which_move(index, "_WhichMoveToForgetText");
                if (slot < 0){
                    break;
                }
                const int old = ram(at + 8 + slot);
                const Label machines = m_source.label("TechnicalMachines");
                bool stays = false;
                for (int hm = 50; hm < 55; hm++){
                    stays |= m_source.rom(machines, hm) == old;
                }
                if (stays){
                    print("_HMCantDeleteText");
                    continue;
                }
                set_buffer(wNameBuffer, move_name(old));
                print("_OneTwoAndText");
                delay(30);
                print_more("_PoofText");
                print_more("_ForgotAndText");
                names();
                put(slot);
                print("_LearnedMove1Text");
                delay(40);
                return true;
            }
        }
        names();
        print("_AbandonLearningText");
        if (yes()){
            print("_DidNotLearnText");
            return false;
        }
    }
}


}
}
