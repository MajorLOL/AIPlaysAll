/*  Game Boy Story Generator: Gold, Silver, Crystal: START menu, team, bag, shops
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  After engine/menus/start_menu.asm, engine/pokemon/mon_menu.asm, party_menu.asm,
 *  mon_submenu.asm, engine/items/pack.asm, mart.asm, tmhm.asm, item_effects.asm and
 *  engine/pokegear/pokegear.asm.
 *
 */

#include <algorithm>
#include <map>
#include "Model_Gen2_Game.h"

namespace GBStoryGen{
namespace Gen2{


namespace{

const int TIMES = 0xf1;

struct Heals{ const char* item; int hp; };
//  data/items/heal_hp.asm
const Heals HEALING[] = {
    {"FRESH_WATER", 50}, {"SODA_POP", 60}, {"LEMONADE", 80}, {"HYPER_POTION", 200}, {"SUPER_POTION", 50}, {"POTION", 20}, {"MAX_POTION", 999},
    {"FULL_RESTORE", 999}, {"MOOMOO_MILK", 100}, {"BERRY", 10}, {"GOLD_BERRY", 30}, {"ENERGYPOWDER", 50}, {"ENERGY_ROOT", 200}, {"RAGECANDYBAR", 20},
    {"BERRY_JUICE", 20},
};
struct Cures{ const char* item; int status; const char* words; };
//  data/items/heal_status.asm: sleep is 7, poison 8, burn 16, freeze 32, paralysis 64.
const Cures CURING[] = {
    {"ANTIDOTE", 0x08, "_CuredOfPoisonText"}, {"BURN_HEAL", 0x10, "_BurnWasHealedText"}, {"ICE_HEAL", 0x20, "_WasDefrostedText"}, {"AWAKENING", 0x07, "_WokeUpText"},
    {"PARLYZ_HEAL", 0x40, "_RidOfParalysisText"}, {"FULL_HEAL", 0xff, "_HealthReturnedText"}, {"HEAL_POWDER", 0xff, "_HealthReturnedText"},
    {"PSNCUREBERRY", 0x08, "_CuredOfPoisonText"}, {"PRZCUREBERRY", 0x40, "_RidOfParalysisText"}, {"BURNT_BERRY", 0x20, "_WasDefrostedText"},
    {"ICE_BERRY", 0x10, "_BurnWasHealedText"}, {"MINT_BERRY", 0x07, "_WokeUpText"}, {"MIRACLEBERRY", 0xff, "_HealthReturnedText"},
};

}


//
//  START
//

Task<void> Game::start_menu(){
    const int position = text().address("wBattleMenuCursorPosition");
    m_queued_script = -1;
    window_on();
    while (true){
        std::vector<std::string> entries;
        if ((get(m_at.wStatusFlags) & 1) != 0){
            entries.push_back("POKéDEX");
        }
        if (team_size() > 0){
            entries.push_back("POKéMON");
        }
        entries.push_back("PACK");
        if ((get(m_at.wPokegearFlags) & 0x80) != 0){
            entries.push_back("POKéGEAR");
        }
        entries.push_back(player_name());
        entries.push_back("SAVE");
        entries.push_back("OPTION");
        entries.push_back("EXIT");
        m_cells.fill(-1);
        m_text_open = false;
        m_dirty = true;
        box(10, 0, 19, 2 * (int)entries.size() + 1);
        if ((get(m_at.wOptions + 5) & 1) != 0){
            box(0, 13, 9, 17);
        }
        const int chosen = co_await column_in(11, 2, entries, std::max(1, get(position)), true, true);
        if (chosen == 0){
            break;
        }
        set(position, chosen);
        const std::string& entry = entries[(size_t)chosen - 1];
        if (entry == "EXIT"){
            break;
        }
        bool ends = false;
        if (entry == "POKéDEX" && chosen == 1){
            co_await pokedex();
        }else if (entry == "POKéMON"){
            co_await Frames{16};
            while (true){
                const int member = co_await team_menu("Choose a POKéMON.");
                if (member < 0){
                    break;
                }
                if (co_await member_menu(member) == 2){
                    ends = true;
                    break;
                }
            }
        }else if (entry == "PACK"){
            co_await Frames{16};
            ends = co_await bag(false) == 1;
        }else if (entry == "POKéGEAR"){
            co_await pokegear();
        }else if (entry == "SAVE"){
            ends = co_await save_menu();
        }else if (entry == "OPTION"){
            co_await options();
        }else{
            co_await trainer_card();
        }
        co_await Frames{10};
        if (ends){
            break;
        }
    }
    m_cells.fill(-1);
    m_dirty = true;
    m_text_open = false;
    if (m_queued_script < 0){
        window_off();
    }
    co_await Frames{6};
}


//
//  The team
//

void Game::draw_team(const std::vector<std::string>& beside){
    clear_screen();
    const int count = team_size();
    for (int c = 0; c < count; c++){
        const int y = 1 + 2 * c;
        write(3, y, is_egg(c) ? "EGG" : nickname(c));
        if (is_egg(c)){
            continue;
        }
        const int place = mon(c);
        put(8, y + 1, 0x6e);
        write(9, y + 1, std::to_string(get(place + Mon::LEVEL)));
        const int status = get(place + Mon::STATUS);
        const char* const word =
            hp_of(c) == 0 ? "FNT" : (status & 7) != 0 ? "SLP" : (status & 8) != 0 ? "PSN" : (status & 16) != 0 ? "BRN" : (status & 32) != 0 ? "FRZ" : (status & 64) != 0 ? "PAR" : "";
        write(5, y + 1, word);
        if ((size_t)c < beside.size()){
            write(12, y + 1, beside[(size_t)c]);
        }else{
            write_number(13, y, hp_of(c), 3);
            write(16, y, "/");
            write_number(17, y, big(place + Mon::MAX_HP, 2), 3);
            const int full = std::max(1, big(place + Mon::MAX_HP, 2));
            put(11, y + 1, 0x60);
            put(12, y + 1, 0x61);
            for (int k = 0; k < 6; k++){
                put(13 + k, y + 1, 0x62 + std::clamp(48 * hp_of(c) / full - 8 * k, 0, 8));
            }
            put(19, y + 1, 0x6b);
        }
    }
}
Task<int> Game::team_menu(std::string question, std::vector<std::string> beside, bool back, int first){
    draw_team(beside);
    window_on();
    const int count = team_size();
    if (back){
        write(1, 1 + 2 * count, "CANCEL");
    }
    box(0, 14, 19, 17);
    write(1, 16, question);
    m_text_open = false;
    const int remembered = text().address("wPartyMenuCursor");
    Cursor cursor;
    cursor.x = 0;
    cursor.y = 1;
    cursor.rows = back ? count + 1 : count;
    cursor.flags = MENU_WRAP | 0x40;
    cursor.row = first > 0 ? first : get(remembered);
    cursor.row = cursor.row < 1 || cursor.row > count ? 1 : cursor.row;
    const int button = co_await choose(cursor);
    place_cursor(cursor, 0xec);
    if (cursor.row > count){
        co_return -1;
    }
    set(remembered, cursor.row);
    if (button != A){
        co_return -1;
    }
    set(m_at.wCurPartyMon, cursor.row - 1);
    set(m_at.wCurPartySpecies, species_of(cursor.row - 1));
    co_await Frames{8};
    co_return cursor.row - 1;
}

//  What can be done with one of them. 2: back to the map, where a script goes on.
Task<int> Game::member_menu(int member){
    //  data/mon_menu.asm
    static const char* const FIELD[] = {
        "CUT", "FLY", "SURF", "STRENGTH", "FLASH", "WATERFALL", "WHIRLPOOL", "DIG", "TELEPORT", "SOFTBOILED", "HEADBUTT", "ROCK_SMASH", "MILK_DRINK",
        "SWEET_SCENT",
    };
    std::vector<std::string> entries;
    std::vector<int> moves_here;
    if (!is_egg(member)){
        for (int c = 0; c < 4; c++){
            const int known = get(mon(member) + Mon::MOVES + c);
            for (const char* const one : FIELD){
                if (known != 0 && known == number(one)){
                    entries.push_back(move(known).name);
                    moves_here.push_back(known);
                }
            }
        }
    }
    entries.push_back("STATS");
    entries.push_back("SWITCH");
    if (!is_egg(member)){
        entries.push_back("MOVE");
        entries.push_back("ITEM");
    }
    if (entries.size() < 8){
        entries.push_back("CANCEL");
    }
    clear_area(1, 15, 18, 2);
    const int top = 18 - 2 * ((int)entries.size() + 1);
    const int chosen = co_await column(6, std::max(0, top), 19, 17, entries);
    if (chosen == 0 || entries[(size_t)chosen - 1] == "CANCEL"){
        co_return 0;
    }
    if (chosen <= (int)moves_here.size()){
        co_return co_await field_move(member, moves_here[(size_t)chosen - 1]);
    }
    const std::string& entry = entries[(size_t)chosen - 1];
    if (entry == "STATS"){
        co_await stats_screen(member);
    }else if (entry == "SWITCH"){
        if (team_size() < 2){
            co_return 0;
        }
        const int other = co_await team_menu("Move to where?", {}, true, member + 1);
        if (other >= 0 && other != member){
            for (int c = 0; c < Mon::LENGTH; c++){
                std::swap(m_ram[(size_t)(mon(member) + c)], m_ram[(size_t)(mon(other) + c)]);
            }
            for (int c = 0; c < 11; c++){
                std::swap(m_ram[(size_t)(nickname_place(member) + c)], m_ram[(size_t)(nickname_place(other) + c)]);
                std::swap(m_ram[(size_t)(m_at.wPartyMonOTs + 11 * member + c)], m_ram[(size_t)(m_at.wPartyMonOTs + 11 * other + c)]);
            }
            std::swap(m_ram[(size_t)(m_at.wPartySpecies + member)], m_ram[(size_t)(m_at.wPartySpecies + other)]);
            co_await Frames{20};
        }
    }else if (entry == "MOVE"){
        //  The list of its moves: B leaves it.
        clear_screen();
        box(0, 1, 19, 11);
        for (int c = 0; c < 4; c++){
            const int known = get(mon(member) + Mon::MOVES + c);
            write(2, 3 + 2 * c, known == 0 ? "-" : move(known).name);
        }
        co_await wait_button(false);
    }else if (entry == "ITEM"){
        const int what = co_await column(12, 12, 19, 17, {"GIVE", "TAKE"});
        if (what == 1){
            int button = 0;
            int pocket = get(m_at.wCurPocket) & 3;
            const int item = co_await pocket_list(pocket, button);
            if (button == A && item > 0){
                co_await hold_item(member, item);
            }
        }else if (what == 2){
            const int held = get(mon(member) + Mon::ITEM);
            set_word(text().address("wMonOrItemNameBuffer"), nickname(member), 11);
            text_box();
            if (held == 0){
                co_await say_label("_PokemonNotHoldingText");
            }else if (!add_item(held, 1)){
                co_await say_label("_ItemStorageFullText");
            }else{
                set(mon(member) + Mon::ITEM, 0);
                set_word(m_at.wStringBuffer1, item_name(held), 13);
                co_await say_label("_PokemonTookItemText");
            }
        }
    }
    co_return 0;
}
Task<void> Game::say_label(std::string label){
    const Cells below = m_cells;
    const std::string words = words_of(label);
    co_await print(words);
    if (words.empty() || words.back() != '\r'){
        co_await wait_button(true);
    }
    m_cells = below;
    m_dirty = true;
}
Task<void> Game::hold_item(int member, int item){
    const int held = get(mon(member) + Mon::ITEM);
    set_word(text().address("wMonOrItemNameBuffer"), nickname(member), 11);
    set_word(m_at.wStringBuffer1, item_name(held != 0 ? held : item), 13);
    set_word(m_at.wStringBuffer2, item_name(item), 13);
    if (m_data->items[(size_t)item].pocket == number("KEY_ITEM") || (m_data->items[(size_t)item].property & 0x80) != 0){
        co_await say_label("_ItemCantHeldText");
        co_return;
    }
    if (held != 0){
        const Cells below = m_cells;
        co_await print_label("_PokemonAskSwapItemText");
        const bool yes = co_await yes_no();
        m_cells = below;
        m_dirty = true;
        if (!yes){
            co_return;
        }
        (void)add_item(held, 1);
    }
    (void)take_item(item, 1);
    set(mon(member) + Mon::ITEM, item);
    co_await say_label(held != 0 ? "_PokemonSwapItemText" : "_PokemonHoldItemText");
}
Task<void> Game::stats_screen(int member){
    //  Three pages; A goes to the next one, B leaves.
    int page = 0;
    while (true){
        clear_screen();
        write(1, 0, nickname(member));
        write(14, 0, "L" + std::to_string(get(mon(member) + Mon::LEVEL)));
        write(1, 4, "PAGE " + std::to_string(page + 1));
        if (page == 0){
            write(0, 9, "HP");
            write_number(1, 10, hp_of(member), 3);
        }
        while (true){
            co_await one_frame();
            poll();
            if (pressed(A | B | PAD_LEFT | PAD_RIGHT)){
                break;
            }
        }
        if (pressed(B) || (pressed(A) && page == 2)){
            break;
        }
        page = pressed(PAD_LEFT) ? (page + 2) % 3 : (page + 1) % 3;
    }
    co_await Frames{10};
}


//
//  Moves on the map
//

int Game::field_move_member(const char* move_name) const{
    const int wanted = number(move_name);
    for (int c = 0; c < team_size(); c++){
        for (int k = 0; k < 4 && !is_egg(c); k++){
            if (get(mon(c) + Mon::MOVES + k) == wanted){
                return c;
            }
        }
    }
    return -1;
}
Task<int> Game::field_move(int member, int number_of){
    set(m_at.wCurPartyMon, member);
    set_word(m_at.wStringBuffer1, nickname(member), 11);
    set_word(m_at.wStringBuffer2, nickname(member), 11);
    const auto is = [&](const char* name){ return number_of == number(name); };
    const int environment = map().environment;
    const int front = facing_tile();
    const char* needed = nullptr;
    const char* queued = nullptr;
    const char* failed = "_CantUseItemText";
    bool good = false;
    if (is("CUT")){
        needed = "ENGINE_HIVEBADGE";
        good = replaced_block("CutTreeBlockPointers") >= 0 && cuts(front);
        queued = "Script_CutFromMenu";
        failed = "_CutNothingText";
    }else if (is("FLASH")){
        needed = "ENGINE_ZEPHYRBADGE";
        good = dark();
        queued = "Script_UseFlash";
    }else if (is("SURF")){
        needed = "ENGINE_FOGBADGE";
        const int state = get(m_at.wPlayerState);
        good = state != 4 && state != 8 && (get(m_at.wBikeFlags) & 2) == 0 && permission(front) == 1 && may_leave(facing()) &&
            body_at(body(0, Body::X) + step_x(facing()), body(0, Body::Y) + step_y(facing()), 0) < 0;
        set(text().address("wSurfingPlayerState"), species_of(member) == number("PIKACHU") ? 8 : 4);
        queued = "SurfFromMenuScript";
        failed = "_CantSurfText";
    }else if (is("FLY")){
        needed = "ENGINE_STORMBADGE";
        good = outdoors(environment);
        if (good && badge(needed)){
            const Cells below = m_cells;
            const int spawn = co_await fly_map();
            m_cells = below;
            m_dirty = true;
            if (spawn < 0){
                co_return 0;
            }
            set(m_at.wDefaultSpawnpoint, spawn);
        }
        queued = "FlyFunction.FlyScript";
    }else if (is("WATERFALL")){
        needed = "ENGINE_RISINGBADGE";
        good = facing() == UP && front == number("COLL_WATERFALL");
        queued = "Script_WaterfallFromMenu";
    }else if (is("WHIRLPOOL")){
        needed = "ENGINE_GLACIERBADGE";
        good = replaced_block("WhirlpoolBlockPointers") >= 0 && (front == number("COLL_WHIRLPOOL") || front == 0x2c);
        queued = "Script_WhirlpoolFromMenu";
    }else if (is("STRENGTH")){
        needed = "ENGINE_PLAINBADGE";
        good = true;
        queued = "Script_StrengthFromMenu";
    }else if (is("DIG")){
        good = can_escape();
        queued = "EscapeRopeOrDig.UsedDigScript";
    }else if (is("TELEPORT")){
        const int spawn = spawn_of(get(m_at.wLastSpawnMapGroup), get(m_at.wLastSpawnMapNumber));
        good = outdoors(environment) && spawn >= 0;
        if (good){
            set(m_at.wDefaultSpawnpoint, spawn);
        }
        queued = "TeleportFunction.TeleportScript";
    }else if (is("HEADBUTT")){
        good = front == number("COLL_HEADBUTT_TREE") || front == 0x1d;
        queued = "HeadbuttFromMenuScript";
    }else if (is("ROCK_SMASH")){
        good = facing_movement() == number("SPRITEMOVEDATA_SMASHABLE_ROCK");
        queued = "RockSmashFromMenuScript";
    }else if (is("SWEET_SCENT")){
        good = true;
        queued = "SweetScentFromMenu.SweetScent";
    }
    if (needed != nullptr && !badge(needed)){
        co_await say_label("_BadgeRequiredText");
        co_return 0;
    }
    if (!good || queued == nullptr){
        co_await say_label(failed);
        co_return 0;
    }
    if (is("DIG")){
        set(m_at.wNextWarp, get(m_at.wDigWarpNumber));
        set(m_at.wNextMapGroup, get(m_at.wDigMapGroup));
        set(m_at.wNextMapNumber, get(m_at.wDigMapNumber));
    }
    m_queued_script = script(queued);
    co_return m_queued_script < 0 ? 0 : 2;
}

//  The town map to fly with.
Task<int> Game::fly_map(){
    const std::vector<std::pair<int, int>>& points = m_data->flypoints;
    const auto visited = [&](int point){
        const int spawn = points[(size_t)point].second;
        return (get(m_at.wVisitedSpawns + spawn / 8) >> spawn % 8 & 1) != 0;
    };
    const int kanto_first = number("KANTO_FLYPOINT");
    const int indigo = number("SPAWN_INDIGO");
    const bool in_kanto = map().landmark >= number("KANTO_LANDMARK") && map().landmark != number("LANDMARK_FAST_SHIP") &&
        (get(m_at.wVisitedSpawns + indigo / 8) >> indigo % 8 & 1) != 0;
    const int first = in_kanto ? kanto_first : number("JOHTO_FLYPOINT");
    const int last = in_kanto ? (int)points.size() - 1 : kanto_first - 1;
    int now = in_kanto ? last : first;
    clear_screen();
    window_on();
    set(m_at.hInMenu, 1);
    co_await Frames{20};
    int answer = -2;
    while (answer == -2){
        put(1, 0, 0x30);
        clear_area(2, 0, 16, 1);
        put(18, 0, 0x31);
        clear_area(1, 1, 18, 2);
        write(2, 0, "Where?");
        std::string name = m_data->landmarks[(size_t)points[(size_t)now].first];
        for (size_t at = name.find("<BSP>"); at != std::string::npos; at = name.find("<BSP>")){
            name.replace(at, 5, " ");
        }
        write(2, 1, name);
        put(18, 1, 0x34);
        set(m_at.wTownMapPlayerIconLandmark, now);
        co_await one_frame();
        poll_repeating();
        if (pressed(B)){
            answer = -1;
        }else if (pressed(A)){
            answer = points[(size_t)now].second;
        }else if (pressed(PAD_UP | PAD_DOWN)){
            const int by = pressed(PAD_UP) ? 1 : -1;
            for (int c = first; c <= last; c++){
                now += by;
                now = now > last ? first : now < first ? last : now;
                if (visited(now)){
                    break;
                }
            }
        }
    }
    set(m_at.hInMenu, 0);
    set(m_at.wTownMapPlayerIconLandmark, answer < 0 ? 0xff : answer);
    co_await Frames{10};
    co_return answer;
}


//
//  The bag
//

//  One pocket after the other: what was chosen with A; 0: CANCEL or B.
Task<int> Game::pocket_list(int& pocket, int& button){
    const int cursors[4] = {
        text().address("wItemsPocketCursor"), text().address("wBallsPocketCursor"), text().address("wKeyItemsPocketCursor"), m_at.wTMHMPocketCursor,
    };
    const int scrolls[4] = {
        text().address("wItemsPocketScrollPosition"), text().address("wBallsPocketScrollPosition"), text().address("wKeyItemsPocketScrollPosition"),
        m_at.wTMHMPocketScrollPosition,
    };
    const int pointers[4] = {m_at.wNumItems, m_at.wNumBalls, m_at.wNumKeyItems, m_at.wTMsHMs};
    const char* const NAMES[4] = {"ITEMS", "BALLS", "KEY", "TM HM"};
    window_on();
    while (true){
        set(m_at.wCurPocket, pocket);
        clear_screen();
        write(0, 10, NAMES[pocket]);
        text_box();
        std::vector<int> items;
        if (pocket == 3){
            for (const int item : m_data->machine_items){
                if (item_count(item) > 0){
                    items.push_back(item);
                }
            }
        }else{
            const int width = pocket == 2 ? 1 : 2;
            for (int c = 0; c < get(pointers[pocket]); c++){
                items.push_back(get(pointers[pocket] + 1 + c * width));
            }
        }
        List list;
        list.x = 7;
        list.y = 2;
        list.rows = 5;
        list.count = (int)items.size();
        list.format = pocket == 2 ? 1 : 2;
        list.pointer = pointers[pocket];
        list.machines = pocket == 3;
        list.offset = get(scrolls[pocket]);
        list.row = get(cursors[pocket]) + (pocket == 3 ? 1 : 0);
        list.left_right = []{ return true; };
        list.draw = [&](int entry, int x, int y){
            const int item = items[(size_t)entry];
            if (pocket == 3){
                //  Its number stands left of the cursor.
                const int machine = (int)(std::find(m_data->machine_items.begin(), m_data->machine_items.end(), item) - m_data->machine_items.begin()) + 1;
                write(5, y, machine > 50 ? "H" + std::to_string(machine - 50) : (machine < 10 ? "0" : "") + std::to_string(machine));
                write(x, y, move(machine_move(item)).name);
                if (machine <= 50){
                    put(x + 6, y + 1, TIMES);
                    write_number(x + 7, y + 1, item_count(item), 2);
                }
                return;
            }
            write(x, y, item_name(item));
            if (pocket != 2){
                put(x + 8, y + 1, TIMES);
                write_number(x + 9, y + 1, get(pointers[pocket] + 2 + 2 * entry), 2);
            }
        };
        button = 0;
        const int entry = co_await scroll(list, button);
        set(scrolls[pocket], list.offset);
        set(cursors[pocket], list.row - (pocket == 3 ? 1 : 0));
        if (button == PAD_LEFT || button == PAD_RIGHT){
            pocket = (pocket + (button == PAD_RIGHT ? 1 : 3)) & 3;
            co_await Frames{8};
            continue;
        }
        if (button != A || entry >= (int)items.size()){
            button = B;
            co_return 0;
        }
        set(m_at.wCurItem, items[(size_t)entry]);
        co_return items[(size_t)entry];
    }
}

Task<int> Game::bag(bool in_battle){
    int pocket = get(m_at.wCurPocket) & 3;
    while (true){
        int button = 0;
        const int item = co_await pocket_list(pocket, button);
        if (item == 0){
            co_return 0;
        }
        const Item& what = m_data->items[(size_t)item];
        std::vector<std::string> entries;
        const bool cant_select = (what.property & 0x40) != 0;
        const bool cant_toss = (what.property & 0x80) != 0;
        if (in_battle){
            if (what.battle_menu != 0 && pocket != 3){
                entries.push_back("USE");
            }
        }else if (pocket == 3){
            entries.push_back("USE");
            if (!cant_toss){
                entries.push_back("GIVE");
            }
        }else{
            if (what.field_menu != 0 || cant_toss){
                entries.push_back("USE");
            }
            if (!cant_toss){
                entries.push_back("GIVE");
                entries.push_back("TOSS");
            }
            if (!cant_select){
                entries.push_back("SEL");
            }
        }
        entries.push_back("QUIT");
        const int chosen = co_await column(13, 11 - 2 * (int)entries.size(), 19, 11, entries);
        const std::string entry = chosen == 0 ? "QUIT" : entries[(size_t)chosen - 1];
        if (entry == "QUIT"){
            continue;
        }
        set_word(m_at.wStringBuffer1, item_name(item), 13);
        set_word(m_at.wStringBuffer2, item_name(item), 13);
        if (entry == "GIVE"){
            if (team_size() == 0){
                co_await print_label("_YouDontHaveAMonText");
                continue;
            }
            const int member = co_await team_menu("To which <PKMN>?");
            if (member >= 0 && !is_egg(member)){
                co_await hold_item(member, item);
            }
        }else if (entry == "TOSS"){
            co_await toss(item);
        }else if (entry == "SEL"){
            set(m_at.wRegisteredItem, item);
            set(m_at.wWhichRegisteredItem, pocket << 6 | 1);
            co_await print_label("_RegisteredItemText");
            co_await wait_button(false);
        }else if (in_battle){
            if (what.battle_menu == number("ITEMMENU_PARTY")){
                const int done = co_await heal_with(item, true);
                if (done == 1){
                    co_return -1;
                }
                continue;
            }
            if (what.battle_menu == number("ITEMMENU_CLOSE")){
                co_return item;
            }
            co_await print_label("_OakThisIsntTheTimeText");
        }else{
            const int done = pocket == 3 ? co_await teach(item) : co_await use_item(item);
            if (done == 2){
                co_return 1;
            }
        }
    }
}
Task<void> Game::toss(int item){
    co_await print_label("_AskThrowAwayText");
    const int count = co_await quantity(15, 9, item_count(item), 0);
    if (count == 0){
        co_return;
    }
    set(m_at.wItemQuantityChange, count);
    co_await print_label("_AskQuantityThrowAwayText");
    if (co_await yes_no()){
        (void)take_item(item, count);
        co_await print_label("_ThrewAwayText");
    }
}

Task<int> Game::teach(int item){
    const int taught = machine_move(item);
    const bool hm = (int)(std::find(m_data->machine_items.begin(), m_data->machine_items.end(), item) - m_data->machine_items.begin()) >= 50;
    set_word(m_at.wStringBuffer2, move(taught).name, 13);
    co_await print_label(hm ? "_BootedHMText" : "_BootedTMText");
    co_await print_label("_ContainedMoveText");
    if (!co_await yes_no()){
        co_return 0;
    }
    std::vector<std::string> beside;
    for (int c = 0; c < team_size(); c++){
        beside.push_back(is_egg(c) ? "" : can_learn(species_of(c), taught) ? "ABLE" : "NOT ABLE");
    }
    int member = -1;
    while (true){
        member = co_await team_menu("Teach which <PKMN>?", beside);
        if (member < 0){
            co_return 0;
        }
        if (!is_egg(member)){
            break;
        }
    }
    set_word(m_at.wStringBuffer1, nickname(member), 11);
    set_word(text().address("wMonOrItemNameBuffer"), nickname(member), 11);
    set_word(m_at.wStringBuffer2, move(taught).name, 13);
    if (!can_learn(species_of(member), taught)){
        co_await print_label("_TMHMNotCompatibleText");
        co_return 0;
    }
    for (int c = 0; c < 4; c++){
        if (get(mon(member) + Mon::MOVES + c) == taught){
            co_await print_label("_KnowsMoveText");
            co_return 0;
        }
    }
    if (co_await learn_move(member, taught) && !hm){
        add_happiness(member, number("HAPPINESS_LEARNMOVE"));
        (void)take_item(item, 1);
    }
    co_return 1;
}


//
//  Using something
//

//  0: no effect, 1: used, -1: B.
Task<int> Game::heal_with(int item, bool in_battle){
    const auto is = [&](const char* name){ return item == number(name); };
    const int member = co_await team_menu("Use on which <PKMN>?");
    if (member < 0){
        co_return -1;
    }
    if (is_egg(member)){
        co_await print_label("_ItemCantUseOnEggText");
        co_return 0;
    }
    const int place = mon(member);
    const bool active = in_battle && get(m_at.wCurBattleMon) == member;
    const int hp_before = hp_of(member);
    const int full = big(place + Mon::MAX_HP, 2);
    set_word(m_at.wStringBuffer1, nickname(member), 11);
    std::string words;
    int bitter = 0;

    const auto cure = [&](int status){
        const int now = get(place + Mon::STATUS);
        const bool confused = active && status == 0xff && (get(m_at.wPlayerSubStatus3) & 0x80) != 0;
        if ((now & status) == 0 && !confused){
            return false;
        }
        set(place + Mon::STATUS, 0);
        if (active){
            set(m_at.wBattleMon + 0x0e, 0);
            set(m_at.wPlayerSubStatus5, get(m_at.wPlayerSubStatus5) & ~1);
            set(m_at.wPlayerSubStatus1, get(m_at.wPlayerSubStatus1) & ~1);
            if (status == 0xff){
                set(m_at.wPlayerSubStatus3, get(m_at.wPlayerSubStatus3) & 0x7f);
            }
        }
        return true;
    };
    const auto set_hp = [&](int to){
        set_big(text().address("wCurHPAnimDeltaHP"), 2, to - hp_before);
        set_big(place + Mon::HP, 2, to);
        if (active){
            set_big(m_at.wBattleMon + 0x10, 2, to);
        }
    };

    if (is("REVIVE") || is("MAX_REVIVE") || is("REVIVAL_HERB")){
        if (hp_before == 0){
            set_hp(is("REVIVE") ? std::max(1, full / 2) : full);
            words = "_RevitalizedText";
            bitter = is("REVIVAL_HERB") ? number("HAPPINESS_REVIVALHERB") : 0;
            if (in_battle){
                m_revived = m_revived | 1 << member;
            }
        }
    }else if (is("ETHER") || is("MAX_ETHER") || is("ELIXER") || is("MAX_ELIXER") || is("MYSTERYBERRY") || is("PP_UP")){
        const bool all = is("ELIXER") || is("MAX_ELIXER");
        int first = 0, last = 3;
        if (!all){
            co_await print_label(is("PP_UP") ? "_RaiseThePPOfWhichMoveText" : "_RestoreThePPOfWhichMoveText");
            std::vector<std::string> names;
            for (int c = 0; c < 4 && get(place + Mon::MOVES + c) != 0; c++){
                names.push_back(move(get(place + Mon::MOVES + c)).name);
            }
            const int chosen = co_await column(4, 2, 19, 11, names);
            if (chosen == 0){
                co_return -1;
            }
            first = last = chosen - 1;
        }
        bool changed = false;
        for (int c = first; c <= last; c++){
            const int known = get(place + Mon::MOVES + c);
            if (known == 0){
                continue;
            }
            const int now = get(place + Mon::PP + c);
            if (is("PP_UP")){
                if (now >> 6 < 3){
                    set(place + Mon::PP + c, now + 0x40 + std::min(7, move(known).pp / 5));
                    changed = true;
                }
                continue;
            }
            const int most = full_pp(place, c);
            const int more = is("MAX_ETHER") || is("MAX_ELIXER") ? 99 : is("MYSTERYBERRY") ? 5 : 10;
            if ((now & 63) < most){
                set(place + Mon::PP + c, (now & 0xc0) | std::min(most, (now & 63) + more));
                changed = true;
            }
            if (active){
                set(m_at.wBattleMon + 8 + c, get(place + Mon::PP + c));
            }
        }
        if (changed){
            (void)take_item(item, 1);
            co_await print_label(is("PP_UP") ? "_PPsIncreasedText" : "_PPRestoredText");
            co_return 1;
        }
    }else if (is("RARE_CANDY")){
        const int level = get(place + Mon::LEVEL);
        if (level < 100){
            set(place + Mon::LEVEL, level + 1);
            set(m_at.wCurPartyLevel, level + 1);
            set_big(place + Mon::EXP, 3, experience_for(get(place), level + 1));
            write_stats(place, true);
            (void)take_item(item, 1);
            draw_team({});
            co_await print_label("_GrewToLevelText");
            box(9, 0, 19, 11);
            co_await wait_button(false);
            co_await learn_by_level(member, get(place), level + 1);
            (void)co_await evolve(member, 0);
            co_return 1;
        }
    }else if (is("HP_UP") || is("PROTEIN") || is("IRON") || is("CARBOS") || is("CALCIUM")){
        const int which = is("HP_UP") ? 0 : is("PROTEIN") ? 1 : is("IRON") ? 2 : is("CARBOS") ? 3 : 4;
        const int at = place + Mon::STAT_EXP + 2 * which;
        if (get(at) < 100){
            const char* const NAMES[] = {"HEALTH", "ATTACK", "DEFENSE", "SPEED", "SPECIAL"};
            set(at, get(at) + 10);
            write_stats(place, true);
            (void)take_item(item, 1);
            set_word(m_at.wStringBuffer2, NAMES[which], 13);
            co_await print_label("_ItemStatRoseText");
            co_return 1;
        }
    }else{
        if (hp_before > 0){
            for (const Heals& one : HEALING){
                if (is(one.item) && hp_before < full){
                    set_hp(std::min(full, hp_before + one.hp));
                    words = "_RecoveredSomeHPText";
                    bitter = is("ENERGYPOWDER") ? number("HAPPINESS_BITTERPOWDER") : is("ENERGY_ROOT") ? number("HAPPINESS_ENERGYROOT") : 0;
                }
            }
            if (is("FULL_RESTORE")){
                if (cure(0xff) && words.empty()){
                    words = "_HealthReturnedText";
                }
            }
            for (const Cures& one : CURING){
                if (is(one.item) && cure(one.status)){
                    words = one.words;
                    bitter = is("HEAL_POWDER") ? number("HAPPINESS_BITTERPOWDER") : 0;
                }
            }
        }
    }
    if (words.empty()){
        co_await print_label("_ItemWontHaveEffectText");
        co_return 0;
    }
    (void)take_item(item, 1);
    co_await Frames{40};
    draw_team({});
    co_await print_label(words);
    co_await Frames{50};
    co_await wait_button(true);
    if (bitter != 0){
        add_happiness(member, bitter);
        co_await print_label("_ItemLooksBitterText");
    }
    co_return 1;
}

//  0: nothing, 1: used, 2: back to the map, where a script goes on.
Task<int> Game::use_item(int item){
    const auto is = [&](const char* name){ return item == number(name); };
    const Item& what = m_data->items[(size_t)item];
    const auto queue = [&](const char* label){
        m_queued_script = script(label);
        return m_queued_script < 0 ? 0 : 2;
    };
    if (is("BICYCLE")){
        const int state = get(m_at.wPlayerState);
        const bool place = outdoors(map().environment) || map().environment == number("CAVE") || map().environment == number("GATE");
        if (place && permission(get(m_at.wPlayerTileCollision)) == 0 && (state == 0 || state == 1)){
            if (state == 0){
                co_return queue("Script_GetOnBike");
            }
            co_return queue((get(m_at.wBikeFlags) & 2) != 0 ? "Script_CantGetOffBike" : "Script_GetOffBike");
        }
    }else if (is("OLD_ROD") || is("GOOD_ROD") || is("SUPER_ROD")){
        const int state = get(m_at.wPlayerState);
        const bool water = permission(facing_tile()) == 1 &&
            body_at(body(0, Body::X) + step_x(facing()), body(0, Body::Y) + step_y(facing()), 0) < 0;
        if (state != 4 && state != 8 && water){
            co_return queue(go_fishing(is("OLD_ROD") ? 0 : is("GOOD_ROD") ? 1 : 2));
        }
    }else if (is("ESCAPE_ROPE")){
        if (can_escape()){
            set(m_at.wNextWarp, get(m_at.wDigWarpNumber));
            set(m_at.wNextMapGroup, get(m_at.wDigMapGroup));
            set(m_at.wNextMapNumber, get(m_at.wDigMapNumber));
            (void)take_item(item, 1);
            co_return queue("EscapeRopeOrDig.UsedEscapeRopeScript");
        }
    }else if (is("REPEL") || is("SUPER_REPEL") || is("MAX_REPEL")){
        if (get(m_at.wRepelEffect) != 0){
            co_await print_label("_RepelUsedEarlierIsStillInEffectText");
            co_return 0;
        }
        set(m_at.wRepelEffect, is("REPEL") ? 100 : is("SUPER_REPEL") ? 200 : 250);
        co_await print_label("_ItemUsedText");
        co_await wait_button(true);
        (void)take_item(item, 1);
        co_return 1;
    }else if (is("SQUIRTBOTTLE")){
        co_return queue("_Squirtbottle.SquirtbottleScript");
    }else if (is("ITEMFINDER")){
        bool there = false;
        for (const BgEvent& sign : map().signs){
            const int line = sign.type == number("BGEVENT_ITEM") ? text().find(sign.script) : -1;
            const int dx = player_x() + 5 - sign.x;
            const int dy = player_y() + 4 - sign.y;
            there = there || (line >= 0 && dx >= 0 && dx < 10 && dy >= 0 && dy < 9 && !event((int)value(text().arguments(line)[1])));
        }
        co_return queue(there ? "ItemFinder.Script_FoundSomething" : "ItemFinder.Script_FoundNothing");
    }else if (is("SACRED_ASH")){
        bool fainted = false;
        for (int c = 0; c < team_size(); c++){
            fainted = fainted || (!is_egg(c) && hp_of(c) == 0);
        }
        if (fainted){
            (void)take_item(item, 1);
            co_return queue("SacredAshScript");
        }
    }else if (is("COIN_CASE")){
        co_await print("Coins:\n" + std::to_string(big(m_at.wCoins, 2)));
        co_await wait_button(false);
        co_return 0;
    }else if (is("CARD_KEY")){
        if (map().constant == "RADIO_TOWER_3F" && facing() == UP && player_x() == 14 && player_y() == 3){
            co_return queue("_CardKey.CardKeyScript");
        }
    }else if (is("BASEMENT_KEY")){
        if (map().constant == "GOLDENROD_UNDERGROUND" && player_x() + step_x(facing()) == 18 && player_y() + step_y(facing()) == 6){
            co_return queue("_BasementKey.BasementKeyScript");
        }
    }else if (what.field_menu == number("ITEMMENU_PARTY")){
        if (is("MOON_STONE") || is("FIRE_STONE") || is("WATER_STONE") || is("THUNDERSTONE") || is("LEAF_STONE") || is("SUN_STONE")){
            std::vector<std::string> beside;
            for (int c = 0; c < team_size(); c++){
                beside.push_back(is_egg(c) ? "" : evolution_of(c, item, false) != 0 ? "ABLE" : "NOT ABLE");
            }
            const int member = co_await team_menu("Use on which <PKMN>?", beside);
            if (member < 0){
                co_return 0;
            }
            if (co_await evolve(member, item)){
                (void)take_item(item, 1);
                co_return 1;
            }
            co_await print_label("_ItemWontHaveEffectText");
            co_return 0;
        }
        const int done = co_await heal_with(item, false);
        co_return done == 1 ? 1 : 0;
    }
    co_await print_label("_OakThisIsntTheTimeText");
    co_return 0;
}


//
//  Shops
//

void Game::draw_money(int left, int top){
    box(left, top, left + 9, top + 2);
    const std::string sum = "¥" + std::to_string(money());
    write(left + 9 - (int)sum.size() + 1, top + 1, sum);
}
Task<void> Game::shop(int kind, int mart){
    static const std::map<int, std::string> KINDS = {{0, "Mart"}, {1, "HerbalLady"}, {2, "BargainShop"}, {3, "Pharmacy"}, {4, "Mart"}};
    const std::string own = KINDS.count(kind) != 0 ? KINDS.at(kind) : "Mart";
    std::vector<std::pair<int, int>> goods;     //  Item, price
    if (kind == 2 || kind == 4){
        //  Lists with prices of their own.
        const bool champion = engine_flag(number("ENGINE_CREDITS_SKIP"));
        const std::string label = kind == 2 ? "BargainShopData" : champion ? "RooftopSaleMart2" : "RooftopSaleMart1";
        const std::vector<int64_t> numbers = text().numbers(text().find(label));
        for (size_t c = 1; c + 1 < numbers.size() && numbers[c] != -1 && numbers[c] != 0xff; c += 2){
            goods.emplace_back((int)numbers[c], (int)numbers[c + 1]);
        }
    }else if (mart >= 0 && (size_t)mart < m_data->marts.size()){
        for (const int item : m_data->marts[(size_t)mart]){
            goods.emplace_back(item, m_data->items[(size_t)item].price);
        }
    }
    window_on();
    if (kind != 0){
        const std::string intro = kind == 1 ? "_HerbShopLadyIntroText" : kind == 2 ? "_BargainShopIntroText" : kind == 3 ? "_PharmacyIntroText" : "_MartWelcomeText";
        co_await say_label(intro);
        co_await buy(kind, goods);
        co_await say_label(kind == 4 ? "_MartComeAgainText" : "_" + own + "ComeAgainText");
        co_return;
    }
    co_await print_label("_MartWelcomeText");
    while (true){
        const int chosen = co_await column(0, 0, 7, 8, {"BUY", "SELL", "QUIT"});
        if (chosen == 1){
            co_await buy(kind, goods);
        }else if (chosen == 2){
            co_await sell();
        }else{
            break;
        }
        co_await print_label("_MartAskMoreText");
    }
    co_await say_label("_MartComeAgainText");
}
Task<void> Game::buy(int kind, std::vector<std::pair<int, int>> goods){
    static const std::map<int, std::string> KINDS = {{0, "Mart"}, {1, "HerbalLady"}, {2, "BargainShop"}, {3, "Pharmacy"}, {4, "Mart"}};
    const std::string own = KINDS.count(kind) != 0 ? KINDS.at(kind) : "Mart";
    const Cells below = m_cells;
    set(m_at.wCurMartCount, (int)goods.size());
    for (size_t c = 0; c < goods.size(); c++){
        set(m_at.wCurMartCount + 1 + (int)c, goods[c].first);
    }
    set(m_at.wCurMartCount + 1 + (int)goods.size(), 0xff);
    co_await Frames{16};
    int offset = 0, row = 1;
    while (true){
        clear_screen();
        draw_money(10, 0);
        box(0, 2, 19, 12);
        text_box();
        List list;
        list.x = 1;
        list.y = 4;
        list.rows = 4;
        list.count = (int)goods.size();
        list.pointer = m_at.wCurMartCount;
        list.offset = offset;
        list.row = row;
        list.draw = [&](int entry, int x, int y){
            write(x, y, item_name(goods[(size_t)entry].first));
            const std::string price = "¥" + std::to_string(goods[(size_t)entry].second);
            write(18 - (int)m_data->encode(price).size(), y + 1, price);
        };
        int button = 0;
        const int entry = co_await scroll(list, button);
        offset = list.offset;
        row = list.row;
        if (button != A || entry >= (int)goods.size()){
            break;
        }
        const auto [item, price] = goods[(size_t)entry];
        const bool special = kind == 2;
        set(m_at.wCurItem, item);
        set_word(m_at.wStringBuffer2, item_name(item), 13);
        int count = 1;
        if (special){
            if ((get(text().address("wBargainShopFlags")) >> entry & 1) != 0){
                co_await say_label("_BargainShopSoldOutText");
                continue;
            }
        }else{
            co_await print_label("_" + own + "HowManyText");
            count = co_await quantity(7, 15, 99, price);
        }
        if (count == 0){
            continue;
        }
        set(m_at.wItemQuantityChange, count);
        set_big(text().address("hMoneyTemp"), 3, count * price);
        co_await print_label("_" + own + "FinalPriceText");
        const bool yes = co_await yes_no();
        if (!yes){
            continue;
        }
        if (money() < count * price){
            co_await print_label(special ? "_BargainShopNoFundsText" : "_" + own + "NoMoneyText");
            co_await wait_button(false);
            continue;
        }
        if (!add_item(item, count)){
            co_await print_label("_" + own + "PackFullText");
            co_await wait_button(false);
            continue;
        }
        set_money(money() - count * price);
        if (special){
            const int flags = text().address("wBargainShopFlags");
            set(flags, get(flags) | 1 << entry);
        }
        tell("buys " + std::to_string(count) + " " + item_name(item) + ", " + std::to_string(money()) + " left");
        draw_money(10, 0);
        co_await print_label("_" + own + "ThanksText");
        co_await wait_button(false);
    }
    co_await Frames{16};
    m_cells = below;
    m_dirty = true;
}
Task<void> Game::sell(){
    const Cells below = m_cells;
    int pocket = 0;
    while (true){
        int button = 0;
        const int item = co_await pocket_list(pocket, button);
        if (item == 0){
            break;
        }
        const Item& what = m_data->items[(size_t)item];
        set_word(m_at.wStringBuffer2, item_name(item), 13);
        if ((what.property & 0x80) != 0 || pocket == 2){
            co_await print_label("_MartCantBuyText");
            co_await wait_button(false);
            continue;
        }
        co_await print_label("_MartSellHowManyText");
        box(0, 11, 9, 13);
        const int count = co_await quantity(7, 15, item_count(item), what.price / 2);
        if (count == 0){
            continue;
        }
        set(m_at.wItemQuantityChange, count);
        set_big(text().address("hMoneyTemp"), 3, count * (what.price / 2));
        co_await print_label("_MartSellPriceText");
        if (!co_await yes_no()){
            continue;
        }
        set_money(money() + count * (what.price / 2));
        (void)take_item(item, count);
        tell("sells " + std::to_string(count) + " " + item_name(item));
        co_await print_label("_MartBoughtText");
        co_await wait_button(false);
    }
    m_cells = below;
    m_dirty = true;
}


//
//  Screens to look at
//

Task<void> Game::pokedex(){
    clear_screen();
    write(1, 1, "POKéDEX");
    write(1, 11, "SEEN");
    write_number(5, 12, variable("VAR_DEXSEEN"), 3);
    write(1, 14, "OWN");
    write_number(5, 15, variable("VAR_DEXCAUGHT"), 3);
    while (true){
        co_await one_frame();
        poll();
        if (pressed(B)){
            break;
        }
    }
}
Task<void> Game::trainer_card(){
    for (int page = 0; page < 2; page++){
        clear_screen();
        write(2, 2, "NAME/" + player_name());
        write(2, 4, "MONEY ¥" + std::to_string(money()));
        write(2, 10, page == 0 ? "POKéDEX" : "BADGES");
        while (true){
            co_await one_frame();
            poll();
            if (pressed(A | B)){
                break;
            }
        }
        if (pressed(B)){
            break;
        }
    }
}
Task<void> Game::pokegear(){
    const int flags = get(m_at.wPokegearFlags);
    const auto has = [&](int card){ return card == 0 || (flags >> (card == 1 ? 0 : card == 2 ? 2 : 1) & 1) != 0; };
    const int music = text().address("wMapMusic");
    int card = 0;
    set(m_at.hInMenu, 1);
    while (true){
        set(m_at.wPokegearCard, card);
        clear_screen();
        text_box();
        const bool johto = map().landmark < number("KANTO_LANDMARK") || map().landmark == number("LANDMARK_FAST_SHIP");
        if (card == 0){
            write(6, 6, words_of("_GearTodayText"));
            write(6, 8, hour_words(get(m_at.hHours)) + ":" + (get(m_at.hMinutes) < 10 ? "0" : "") + std::to_string(get(m_at.hMinutes)));
        }else if (card == 1){
            write(2, 2, m_data->landmarks[(size_t)std::clamp(map().landmark, 0, (int)m_data->landmarks.size() - 1)]);
        }else if (card == 2){
            write(1, 14, "Whom do you want");
            write(1, 16, "to call?");
        }else{
            const int knob = get(m_at.wRadioTuningKnob);
            std::string station;
            if (johto){
                station = knob == 16 ? (time_of_day() == 0 ? "POKéDEX Show" : "OAK's POKéMON Talk") : knob == 28 ? "POKéMON Music" : knob == 32 ? "Lucky Channel" : "";
            }else if ((flags & 8) != 0){
                station = knob == 64 ? "Places & People" : knob == 72 ? "Let's All Sing!" : knob == 78 ? "POKé FLUTE" : "";
            }
            write(2, 9, station);
            if (station == "POKé FLUTE"){
                set(music, number("MUSIC_POKE_FLUTE_CHANNEL"));
            }else if (!station.empty()){
                set(music, number("MUSIC_POKEMON_CHANNEL"));
            }
        }
        co_await one_frame();
        poll_repeating();
        if (pressed(B) || (card == 0 && pressed(A | START | SELECT))){
            break;
        }
        if (pressed(PAD_RIGHT)){
            for (int c = card + 1; c < 4; c++){
                if (has(c)){
                    card = c;
                    break;
                }
            }
        }else if (pressed(PAD_LEFT)){
            for (int c = card - 1; c >= 0; c--){
                if (has(c)){
                    card = c;
                    break;
                }
            }
        }else if (card == 3 && pressed(PAD_UP) && get(m_at.wRadioTuningKnob) < 80){
            set(m_at.wRadioTuningKnob, get(m_at.wRadioTuningKnob) + 2);
        }else if (card == 3 && pressed(PAD_DOWN) && get(m_at.wRadioTuningKnob) > 0){
            set(m_at.wRadioTuningKnob, get(m_at.wRadioTuningKnob) - 2);
        }
    }
    set(m_at.hInMenu, 0);
    co_await Frames{10};
}


}
}
