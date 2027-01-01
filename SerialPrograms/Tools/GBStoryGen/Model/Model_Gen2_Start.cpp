/*  Game Boy Story Generator: Gold, Silver, Crystal: title screen, new game, saving
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  After engine/menus/intro_menu.asm, main_menu.asm, save.asm, options_menu.asm
 *  and engine/rtc/timeset.asm.
 *
 */

#include <algorithm>
#include "Model_Gen2_Game.h"

namespace GBStoryGen{
namespace Gen2{


namespace{

const int ARROW_UP_TILE = 0x01;
const int ARROW_DOWN_TILE = 0x02;
const uint64_t DAYS_OF_THE_CLOCK = 140;

const char* const DAYS[7] = {" SUNDAY", " MONDAY", " TUESDAY", "WEDNESDAY", "THURSDAY", " FRIDAY", "SATURDAY"};

}


//
//  The clock
//

//  "MORN 10" as the game shows an hour.
std::string Game::hour_words(int hour) const{
    const std::string part = hour < 4 ? "NITE" : hour < 10 ? "MORN" : hour < 18 ? "DAY" : "NITE";
    const int shown = hour % 12 == 0 ? 12 : hour % 12;
    return part + (shown < 10 ? "  " : " ") + std::to_string(shown);
}
void Game::start_clock(int day, int hour, int minute){
    const uint64_t round = DAYS_OF_THE_CLOCK * 86400;
    const uint64_t wanted = (uint64_t)day * 86400 + (uint64_t)hour * 3600 + (uint64_t)minute * 60;
    const uint64_t start = (wanted + round - m_kept.clock % round) % round;
    set(m_at.wStartDay, (int64_t)(start / 86400));
    set(m_at.wStartHour, (int64_t)(start / 3600 % 24));
    set(m_at.wStartMinute, (int64_t)(start / 60 % 60));
    set(m_at.wStartSecond, (int64_t)(start % 60));
    update_time();
}

//  A box with a value that UP and DOWN change, as long as A does not take it.
Task<int> Game::dial(int count, int first, std::function<void(int value)> draw){
    int now = first;
    set(m_at.hInMenu, 1);
    draw(now);
    co_await Frames{10};
    while (true){
        co_await one_frame();
        poll_repeating();
        if (pressed(A)){
            break;
        }
        if (pressed(PAD_UP)){
            now = (now + 1) % count;
        }else if (pressed(PAD_DOWN)){
            now = (now + count - 1) % count;
        }else{
            continue;
        }
        draw(now);
    }
    set(m_at.hInMenu, 0);
    co_return now;
}

Task<void> Game::set_clock(){
    int hour = 10;
    int minute = 0;
    clear_screen();
    co_await Frames{30};
    co_await print_label("OakTimeWokeUpText");
    while (true){
        co_await print_label("OakTimeWhatTimeIsItText");
        box(3, 7, 19, 10);
        put(11, 7, ARROW_UP_TILE);
        put(11, 10, ARROW_DOWN_TILE);
        hour = co_await dial(24, hour, [this](int value){
            clear_area(4, 9, 15, 1);
            write(4, 9, hour_words(value) + " o'clock");
        });
        clear_area(0, 0, 20, 12);
        co_await print(words_of("_OakTimeWhatHoursText") + "\n" + hour_words(hour) + " o'clock?");
        const bool yes = co_await yes_no();
        if (yes){
            break;
        }
    }
    while (true){
        co_await print_label("OakTimeHowManyMinutesText");
        box(11, 7, 19, 10);
        put(15, 7, ARROW_UP_TILE);
        put(15, 10, ARROW_DOWN_TILE);
        minute = co_await dial(60, minute, [this](int value){
            clear_area(12, 9, 7, 1);
            write_number(12, 9, value, 2);
            write(15, 9, "min.");
        });
        clear_area(0, 0, 20, 12);
        co_await print(words_of("_OakTimeWhoaMinutesText") + " " + std::to_string(minute) + " min.?");
        const bool yes = co_await yes_no();
        if (yes){
            break;
        }
    }
    start_clock(0, hour, minute);
    const char* const response =
        hour < 4 ? "_OakTimeSoDarkText" : hour < 11 ? "_OakTimeOversleptText" : hour < 18 ? "_OakTimeYikesText" : "_OakTimeSoDarkText";
    co_await print(hour_words(hour) + ":" + (minute < 10 ? "0" : "") + std::to_string(minute) + words_of(response));
    co_await wait_button(true);
    clear_screen();
    co_await Frames{30};
}

//  Mom's questions.
Task<void> Game::special_SetDayOfWeek(){
    int day = 0;
    while (true){
        co_await print(words_of("_OakTimeWhatDayIsItText"));
        const Cells below = m_cells;
        box(9, 3, 19, 6);
        put(14, 3, 0xef);
        put(14, 6, 0xf5);
        day = co_await dial(7, day, [this](int value){
            clear_area(10, 5, 9, 1);
            write(10, 5, DAYS[value]);
        });
        m_cells = below;
        m_dirty = true;
        co_await print(std::string(DAYS[day]) + words_of("_OakTimeIsItText"));
        if (co_await yes_no()){
            break;
        }
    }
    start_clock(day, get(m_at.hHours), get(m_at.hMinutes));
}
Task<void> Game::special_InitialSetDSTFlag(){
    set(m_at.wDST, get(m_at.wDST) | 0x80);
    co_await print(hour_words(get(m_at.hHours)) + ":" + (get(m_at.hMinutes) < 10 ? "0" : "") + std::to_string(get(m_at.hMinutes)) + words_of("_DSTIsThatOKText"));
}
Task<void> Game::special_InitialClearDSTFlag(){
    set(m_at.wDST, get(m_at.wDST) & 0x7f);
    co_await print(hour_words(get(m_at.hHours)) + ":" + (get(m_at.hMinutes) < 10 ? "0" : "") + std::to_string(get(m_at.hMinutes)) + words_of("_TimeAskOkayText"));
}


//
//  A new game
//

void Game::begin_memory(){
    for (int c = m_at.wGameData; c < m_at.wGameDataEnd; c++){
        set(c, 0);
    }
    set(m_at.wPlayerID, random(256));
    set(m_at.wPlayerID + 1, random(256));
    set(m_at.wPartySpecies, 0xff);
    set(m_at.wNumItems + 1, 0xff);
    set(m_at.wNumKeyItems + 1, 0xff);
    set(m_at.wNumBalls + 1, 0xff);
    set(m_at.wNumPCItems + 1, 0xff);
    set_sram(m_at.sBoxCount, 0);
    set_sram(m_at.sBoxSpecies, 0xff);
    set_word(m_at.wRivalName, "???", 11);
    set_word(m_at.wMomsName, "MOM", 11);
    set_word(m_at.wRedsName, "RED", 11);
    set_word(m_at.wPlayerName, "", 11);
    set_big(m_at.wMoney, 3, number("START_MONEY"));
    set_big(m_at.wMomsMoney, 3, number("MOM_MONEY"));
    set(m_at.wDefaultSpawnpoint, 0xff);
    //  (What the text speed is when the cartridge has never been saved on.)
    if (get(m_at.wOptions) == 0){
        set(m_at.wOptions, 3);
    }
}

Task<int> Game::name_menu(std::string label){
    MenuShape shape = menu_shape(text().find(label));
    shape.entries.resize(std::min<size_t>(shape.entries.size(), 5));
    const Cells below = m_cells;
    box(shape.left, shape.top, shape.right, shape.bottom);
    write(2, 0, " NAME ");
    const int chosen = co_await column_in(shape.left + 1, shape.top + 2, shape.entries, 1, false, false);
    m_cells = below;
    m_dirty = true;
    if (chosen <= 1){
        std::string name = co_await naming_screen("YOUR NAME?", 7);
        set_word(m_at.wPlayerName, name.empty() ? shape.entries[1] : name, 11);
    }else{
        set_word(m_at.wPlayerName, shape.entries[(size_t)chosen - 1], 11);
    }
    co_return chosen;
}

Task<bool> Game::new_game(){
    begin_memory();
    clear_screen();
    co_await Frames{20};
    if (crystal()){
        co_await print_label("AreYouABoyOrAreYouAGirlText");
        box(6, 4, 12, 9);
        const int chosen = co_await column_in(7, 6, {"Boy", "Girl"}, 1, false, true);
        set(m_at.wPlayerGender, chosen == 2 ? 1 : 0);
        clear_screen();
        co_await Frames{20};
    }
    co_await set_clock();
    co_await Frames{40};
    co_await print_label("OakText1");
    clear_area(0, 0, 20, 18);
    co_await Frames{30};
    co_await print(words_of("OakText2") + "\x0e");
    co_await print_label("OakText4");
    clear_area(0, 0, 20, 18);
    co_await Frames{30};
    co_await print_label("OakText5");
    co_await print_label("OakText6");
    const std::string label = !crystal() ? "NameMenuHeader" : get(m_at.wPlayerGender) == 0 ? "ChrisNameMenuHeader" : "KrisNameMenuHeader";
    (void)co_await name_menu(label);
    co_await print_label("OakText7");
    co_await Frames{80};
    clear_screen();
    m_text_open = false;
    set(m_at.wDefaultSpawnpoint, number("SPAWN_HOME"));
    set(m_at.hMapEntryMethod, number("MAPSETUP_WARP"));
    tell("a new game: " + player_name());
    co_return true;
}


//
//  The save memory
//

void Game::write_save(){
    for (int c = 0; c < m_at.wOptionsEnd - m_at.wOptions; c++){
        set_sram(m_at.sOptions + c, get(m_at.wOptions + c));
    }
    const int length = m_at.wGameDataEnd - m_at.wGameData;
    int sum = 0;
    for (int c = 0; c < length; c++){
        set_sram(m_at.sGameData + c, get(m_at.wGameData + c));
        sum += get(m_at.wGameData + c);
    }
    set_sram(m_at.sCheckValue1, 99);
    set_sram(m_at.sCheckValue2, 127);
    const int place = text().address("sChecksum");
    set_sram(place, sum);
    set_sram(place + 1, sum >> 8);
    tell("saved");
}
bool Game::saved_game() const{
    return sram(m_at.sCheckValue1) == 99 && sram(m_at.sCheckValue2) == 127;
}
void Game::read_save(){
    const int length = m_at.wGameDataEnd - m_at.wGameData;
    for (int c = 0; c < length; c++){
        set(m_at.wGameData + c, sram(m_at.sGameData + c));
    }
}


//
//  Title screen and first menu
//

Task<void> Game::title(){
    m_cells.fill(0x7f);
    m_dirty = true;
    m_text_open = false;
    window_off();
    //  Company names and the film; A or START ends them.
    m_doing = "the film before the title";
    for (int c = 0; c < 1500; c++){
        co_await one_frame();
        poll();
        if (c > 60 && pressed(A | START)){
            break;
        }
    }
    co_await Frames{40};
    m_doing = "the title screen";
    write(3, 9, "PRESS START");
    while (true){
        co_await one_frame();
        poll();
        if (pressed(A | START)){
            break;
        }
    }
    clear_screen();
    co_await Frames{30};
    if (saved_game()){
        for (int c = 0; c < m_at.wOptionsEnd - m_at.wOptions; c++){
            set(m_at.wOptions + c, sram(m_at.sOptions + c));
        }
        for (const int place : {(int)m_at.wStartDay, (int)m_at.wStartHour, (int)m_at.wStartMinute, (int)m_at.wStartSecond}){
            set(place, sram(m_at.sGameData + place - m_at.wGameData));
        }
    }else{
        set(m_at.wOptions, 3);
    }
    m_doing = "the first menu";
    int row = 1;
    while (true){
        clear_screen();
        const bool saved = saved_game();
        std::vector<std::string> entries;
        if (saved){
            entries.push_back("CONTINUE");
        }
        entries.push_back("NEW GAME");
        entries.push_back("OPTION");
        window_on();
        if (saved){
            update_time();
            box(0, 14, 19, 17);
            write(1, 15, DAYS[get(m_at.wCurDay) % 7]);
            write(4, 16, hour_words(get(m_at.hHours)) + ":" + (get(m_at.hMinutes) < 10 ? "0" : "") + std::to_string(get(m_at.hMinutes)));
        }
        box(0, 0, 16, 2 * (int)entries.size() + 1);
        const int chosen = co_await column_in(1, 2, entries, row, true, true);
        if (chosen == 0){
            //  Back to the title screen.
            window_off();
            co_return;
        }
        row = chosen;
        const std::string& entry = entries[(size_t)chosen - 1];
        if (entry == "OPTION"){
            co_await options();
            continue;
        }
        if (entry == "NEW GAME"){
            m_doing = "a new game";
            if (co_await new_game()){
                break;
            }
            continue;
        }
        read_save();
        const int badges = variable("VAR_BADGES");
        box(4, 8, 19, 17);
        write(5, 10, "PLAYER " + player_name());
        write(5, 12, "BADGES");
        write_number(17, 12, badges, 2);
        write(5, 14, "POKéDEX");
        write_number(16, 14, variable("VAR_DEXCAUGHT"), 3);
        write(5, 16, "TIME");
        write_number(13, 16, big(m_at.wGameTimeHours, 2), 3);
        write_number(17, 16, get(m_at.wGameTimeMinutes), 2, true);
        co_await Frames{20};
        bool goes_on = false;
        while (true){
            co_await one_frame();
            poll();
            if (pressed(A)){
                goes_on = true;
                break;
            }
            if (pressed(B)){
                break;
            }
        }
        if (!goes_on){
            continue;
        }
        tell("goes on with the saved game");
        if (get(m_at.wSpawnAfterChampion) == number("SPAWN_LANCE")){
            set(m_at.wSpawnAfterChampion, 0);
            set(m_at.wDefaultSpawnpoint, number("SPAWN_NEW_BARK"));
            set(m_at.hMapEntryMethod, number("MAPSETUP_WARP"));
        }else if (get(m_at.wSpawnAfterChampion) == number("SPAWN_RED")){
            set(m_at.wSpawnAfterChampion, 0);
            set(m_at.wDefaultSpawnpoint, number("SPAWN_MT_SILVER"));
            set(m_at.hMapEntryMethod, number("MAPSETUP_WARP"));
        }else{
            set(m_at.hMapEntryMethod, number("MAPSETUP_CONTINUE"));
        }
        break;
    }
    co_await Frames{30};
    window_off();
    m_cells.fill(-1);
    m_dirty = true;
    m_text_open = false;
    m_doing.clear();
    m_kept.mem_script = -1;
    for (int32_t& place : m_kept.queue_line){
        place = -1;
    }
    update_time();
    m_kept.on_map = 1;
    set(m_at.wMapStatus, 1);
    set(m_at.wMapEventStatus, 0);
    set(m_at.wScriptRunning, 0);
}


//
//  Options
//

Task<void> Game::options(){
    const Cells below = m_cells;
    window_on();
    int row = 0;
    const char* const NAMES[8] = {"TEXT SPEED", "BATTLE SCENE", "BATTLE STYLE", "SOUND", "PRINT", "MENU ACCOUNT", "FRAME", "CANCEL"};
    box(0, 0, 19, 17);
    for (int c = 0; c < 8; c++){
        write(2, 2 + 2 * c, NAMES[c]);
        if (c < 7){
            write(10, 3 + 2 * c, ":");
        }
    }
    const int options_at = m_at.wOptions;
    while (true){
        const int now = get(options_at);
        for (int c = 0; c < 7; c++){
            clear_area(11, 3 + 2 * c, 8, 1);
        }
        write(11, 3, (now & 7) == 1 ? "FAST" : (now & 7) == 5 ? "SLOW" : "MID");
        write(11, 5, (now & 0x80) != 0 ? "OFF" : "ON");
        write(11, 7, (now & 0x40) != 0 ? "SET" : "SHIFT");
        write(11, 9, (now & 0x20) != 0 ? "STEREO" : "MONO");
        write(11, 11, "NORMAL");
        write(11, 13, (get(options_at + 5) & 1) != 0 ? "ON" : "OFF");
        write(11, 15, "TYPE 1");
        for (int c = 0; c < 8; c++){
            put(1, 2 + 2 * c, c == row ? 0xed : 0x7f);
        }
        co_await Frames{3};
        poll_repeating();
        if (pressed(B | START)){
            break;
        }
        if (pressed(PAD_UP)){
            row = (row + 7) % 8;
        }else if (pressed(PAD_DOWN)){
            row = (row + 1) % 8;
        }else if (pressed(A) && row == 7){
            break;
        }else if (pressed(PAD_LEFT | PAD_RIGHT)){
            const int speed_now = now & 7;
            const bool right = pressed(PAD_RIGHT);
            if (row == 0){
                const int next = speed_now == 1 ? (right ? 3 : 5) : speed_now == 5 ? (right ? 1 : 3) : (right ? 5 : 1);
                set(options_at, (now & 0xf0) | next);
            }else if (row < 4){
                set(options_at, now ^ (row == 1 ? 0x80 : row == 2 ? 0x40 : 0x20));
            }else if (row == 5){
                set(options_at + 5, get(options_at + 5) ^ 1);
            }
        }
    }
    co_await Frames{16};
    m_cells = below;
    m_dirty = true;
}


//
//  Saving from the START menu
//

Task<bool> Game::save_menu(){
    const Cells below = m_cells;
    window_on();
    box(4, 0, 19, 9);
    write(5, 2, "PLAYER " + player_name());
    write(5, 4, "BADGES");
    write_number(17, 4, variable("VAR_BADGES"), 2);
    write(5, 6, "POKéDEX");
    write_number(16, 6, variable("VAR_DEXCAUGHT"), 3);
    write(5, 8, "TIME");
    text_box();
    co_await print_label("WouldYouLikeToSaveTheGameText");
    bool yes = co_await yes_no(0, 7);
    if (yes && saved_game()){
        const bool own = sram(m_at.sGameData + m_at.wPlayerID - m_at.wGameData) == get(m_at.wPlayerID) &&
            sram(m_at.sGameData + m_at.wPlayerID + 1 - m_at.wGameData) == get(m_at.wPlayerID + 1);
        co_await print_label(own ? "AlreadyASaveFileText" : "AnotherSaveFileText");
        yes = co_await yes_no(0, 7);
    }
    if (yes){
        const int speed_before = get(m_at.wOptions);
        set(m_at.wOptions, 3);
        co_await print_label("SavingDontTurnOffThePowerText");
        set(m_at.wOptions, speed_before);
        co_await Frames{16 + 32};
        //  (Not during a text that was hurried: the state as it stands on the map.)
        write_save();
        set(m_at.wOptions, 3);
        co_await print_label("SavedTheGameText");
        set(m_at.wOptions, speed_before);
        co_await Frames{60};
    }
    m_cells = below;
    m_dirty = true;
    m_text_open = false;
    co_return yes;
}


}
}
