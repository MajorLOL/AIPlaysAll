/*  Game Boy Story Generator: the model of Pokemon Red, Blue and Yellow
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  From the title screen into the game: the main menu, the introduction, the
 *  names, the options, and the saved game on the cartridge.
 *
 */

#include <algorithm>
#include "Model_Gen1.h"

namespace GBStoryGen{
namespace Gen1{


namespace{

const uint8_t BLANK = 0x7f;
const uint8_t CURSOR = 0xed;
const uint8_t LEFT_CURSOR = 0xec;

}


void Game::title(){
    m_is_quiet = true;
    frame();
    m_is_quiet = false;
    for (;;){
        //  The copyright, then the film: a button ends the film.
        clear(0, 0, 19, 17);
        note("The title screen comes");
        delay(180);
        for (int c = 0; c < 900; c++){
            frame();
            joypad_slowly();
            if (ram(hJoy5) & (KEY_A | KEY_START)){
                break;
            }
        }
        for (;;){
            //  The title jumps in; then START or A.
            clear(0, 0, 19, 17);
            for (int c = 0; c < 16; c++){
                tile(2 + c, 8, (uint8_t)(0x60 + c));
            }
            delay(200);
            ram(hJoyLast) = 0;
            do{
                frame();
                joypad_slowly();
            }while (!(ram(hJoy5) & (KEY_A | KEY_START)));
            delay(70);
            if (main_menu()){
                m_own.in_game = 1;
                m_own.enter = 1;
                return;
            }
        }
    }
}

//  False: back to the title screen (B).
bool Game::main_menu(){
    ram(wOptions) = 3;
    ram(wLetterPrintingDelayFlags) = 1;
    ram(wSaveFileStatus) = 1;
    if (has_save()){
        ram(wSaveFileStatus) = (uint8_t)(read_save() ? 2 : 1);
    }
    for (;;){
        delay(20);
        clear(0, 0, 19, 17);
        const bool saved = ram(wSaveFileStatus) == 2;
        frame_box(0, 0, 14, saved ? 7 : 5);
        int line = 2;
        if (saved){
            write(2, line, "CONTINUE");
            line += 2;
        }
        write(2, line, "NEW GAME");
        write(2, line + 2, "OPTION");
        menu_at(1, 2, saved ? 2 : 1, 0, KEY_A | KEY_B | KEY_START);
        const int keys = menu();
        if (keys & KEY_B){
            return false;
        }
        delay(20);
        const int chosen = ram(wCurrentMenuItem) + (saved ? 0 : 1);
        if (chosen == 2){
            options();
            ram(wOptionsInitialized) = 1;
            continue;
        }
        if (chosen == 1){
            new_game();
            return true;
        }
        frame_box(4, 7, 19, 16);
        write(5, 9, "PLAYER");
        write_name(12, 9, wPlayerName);
        write(5, 11, "BADGES");
        int badges = 0;
        for (int c = 0; c < 8; c++){
            badges += (ram(wObtainedBadges) >> c) & 1;
        }
        write_number(17, 11, badges, 1);
        write(5, 13, "POKeDEX");
        write(5, 15, "TIME");
        write_number(13, 15, ram(wPlayTimeHours), 3);
        write_number(17, 15, ram(wPlayTimeMinutes), 2, true);
        bool on = false;
        ram(hJoyLast) = 0xff;
        for (;;){
            frame();
            joypad();
            if (ram(hJoyPressed) & KEY_A){
                on = true;
                break;
            }
            if (ram(hJoyPressed) & KEY_B){
                break;
            }
        }
        if (!on){
            continue;
        }
        clear(0, 0, 19, 17);
        delay(13);
        note("The saved game goes on");
        ram(wPlayerDirection) = 4;
        if (ram(wNumHoFTeams) && on_map("HALL_OF_FAME")){
            ram(wCurMap) = (uint8_t)c("PALLET_TOWN");
            special_warp();
        }
        set_bit(wStatusFlags6, "BIT_GAME_TIMER_COUNTING");
        delay(20);
        return true;
    }
}


// ---------------------------------------------------------------------------
//  A new game
// ---------------------------------------------------------------------------

void Game::new_game(){
    const uint8_t chosen_options = ram(wOptions);
    std::fill(m_ram.begin() + wMainDataStart, m_ram.begin() + wMainDataEnd, (uint8_t)0);
    ram(wOptions) = chosen_options;
    note("A new game");
    //  InitPlayerData2
    ram(wPlayerID) = random();
    ram(wPlayerID + 1) = random();
    for (const int list : {wPartyCount, wBoxCount, wNumBagItems, wNumBoxItems}){
        ram(list) = 0;
        ram(list + 1) = 0xff;
    }
    ram(wPlayerMoney) = 0;
    ram(wPlayerMoney + 1) = 0x30;
    ram(wPlayerMoney + 2) = 0;
    if (m_source.yellow()){
        ram(wPikachuHappiness) = 90;
        ram(wPikachuMood) = 0x80;
    }
    //  Who is there at the beginning, and who not.
    const Label states = m_source.label("ToggleableObjectStates");
    for (int number = 0; m_source.rom(states, number * 3) != 0xff && number < 256; number++){
        if (m_source.rom(states, number * 3 + 2) == c("OFF")){
            ram(wToggleableObjectFlags + number / 8) |= (uint8_t)(1 << (number % 8));
        }
    }
    add_to(wNumBoxItems, 50, c("POTION"), 1);
    introduction();
    ram(wCurMap) = (uint8_t)c("REDS_HOUSE_2F");
    ram(wLastMap) = 0;
    ram(wLastBlackoutMap) = 0;
    ram(wXCoord) = 3;
    ram(wYCoord) = 6;
    ram(wDestinationWarpID) = 0xff;
    ram(wPlayerDirection) = 4;
    set_bit(wStatusFlags6, "BIT_GAME_TIMER_COUNTING");
    delay(40);
}

void Game::introduction(){
    clear(0, 0, 19, 17);
    delay(60);
    print("_OakSpeechText1");
    delay(30);
    clear(0, 0, 19, 17);
    delay(60);
    print("_OakSpeechText2A");
    delay(40);
    print_more("_OakSpeechText2B");
    delay(30);
    clear(0, 0, 19, 17);
    delay(60);
    print("_IntroducePlayerText");
    const std::string player = ask_name(wPlayerName, "NAME_PLAYER_SCREEN", {"PLAYERNAME1", "PLAYERNAME2", "PLAYERNAME3"});
    print("_YourNameIsText");
    delay(30);
    clear(0, 0, 19, 17);
    delay(60);
    print("_IntroduceRivalText");
    const std::string rival = ask_name(wRivalName, "NAME_RIVAL_SCREEN", {"RIVALNAME1", "RIVALNAME2", "RIVALNAME3"});
    print("_HisNameIsText");
    delay(30);
    clear(0, 0, 19, 17);
    delay(60);
    print("_OakSpeechText3");
    delay(100);
    clear(0, 0, 19, 17);
    note("The player is " + player + ", the rival " + rival);
}

//  Three names to choose from, or one letter by letter.
std::string Game::ask_name(int address, const char* kind, const std::vector<std::string>& names){
    delay(20);
    frame_box(0, 0, 10, 11);
    write(3, 0, "NAME");
    const bool rival = std::string(kind) == "NAME_RIVAL_SCREEN";
    //  The list as the game has it: "NEW NAME" and three names after it.
    const Label list = m_source.label(rival ? "DefaultNamesRival" : "DefaultNamesPlayer");
    std::vector<std::vector<uint8_t>> letters_of(1);
    for (int c = 0; c < 60 && m_source.rom(list, c) != 0x50; c++){
        const uint8_t letter = m_source.rom(list, c);
        if (letter == 0x4e){
            letters_of.emplace_back();
        }else{
            letters_of.back().push_back(letter);
        }
    }
    for (size_t c = 0; c < letters_of.size(); c++){
        write_bytes(2, 2 + (int)c * 2, letters_of[c]);
    }
    menu_at(1, 2, (int)std::min(letters_of.size() - 1, names.size()), 0, KEY_A);
    menu();
    const size_t chosen = ram(wCurrentMenuItem);
    if (chosen == 0){
        do{
            name_screen(address, rival ? "RIVAL's NAME?" : "YOUR NAME?");
        }while (ram(wStringBuffer) == 0x50);
        clear(0, 0, 19, 17);
        delay(3);
    }else{
        clear(0, 0, 10, 11);
        delay(10);
        copy_name(address, letters_of[chosen], 11);
        delay(21);
    }
    return name_in(address);
}

//  The letters, nine in a row; "address": where the name goes.
void Game::name_screen(int address, const char* what){
    const Tiles before = screen_tiles();
    const int most = address == wPlayerName || address == wRivalName ? 7 : 10;
    set_bit(wStatusFlags5, "BIT_NO_TEXT_DELAY");
    clear(0, 0, 19, 17);
    delay(3);
    frame_box(0, 4, 19, 14);
    write(0, 1, what);
    ram(wTopMenuItemY) = 3;
    ram(wTopMenuItemX) = 1;
    ram(wCurrentMenuItem) = 1;
    ram(wLastMenuItem) = 1;
    ram(wMaxMenuItem) = 7;
    ram(wAlphabetCase) = 0;
    ram(hJoy7) = 0;
    std::vector<uint8_t> name;
    //  From the top: the letters of a page; ED is the sign of money there.
    const auto page = [&]{
        const Label from = m_source.has("UpperCaseAlphabet")
            ? m_source.label(ram(wAlphabetCase) ? "LowerCaseAlphabet" : "UpperCaseAlphabet") : Label();
        clear(1, 5, 18, 13);
        int at = 0;
        for (int row = 0; row < 5; row++){
            for (int column = 0; column < 9; column++){
                tile(2 + column * 2, 5 + row * 2, m_source.rom(from, at++));
            }
        }
        for (int c = 0; m_source.rom(from, at) != 0x50 && c < 12; c++){
            tile(2 + c, 15, m_source.rom(from, at++));
        }
        delay(3);
    };
    page();
    const auto erase = [&]{
        for (int row = 5; row <= 15; row += 2){
            for (int column = 1; column < 19; column += 2){
                if (tile_at(column, row) == CURSOR){
                    tile(column, row, BLANK);
                }
            }
        }
    };
    for (bool done = false; !done;){
        for (int c = 0; c < 10; c++){
            tile(10 + c, 2, c < (int)name.size() ? name[(size_t)c] : BLANK);
            tile(10 + c, 3, (uint8_t)(c >= most ? BLANK : c == std::min((int)name.size(), most - 1) ? 0x77 : 0x76));
        }
        if ((int)name.size() == most){
            erase();
            ram(wTopMenuItemX) = 0x11;
            ram(wCurrentMenuItem) = 5;
        }
        bool more = true;
        while (more){
            erase();
            place_cursor();
            do{
                frame();
                joypad_slowly();
            }while (!ram(hJoyPressed));
            const uint8_t keys = ram(hJoyPressed);
            uint8_t& row = ram(wCurrentMenuItem);
            uint8_t& column = ram(wTopMenuItemX);
            if (keys & KEY_DOWN){
                row++;
                if (row == 7){
                    row = 1;
                    column = 1;
                }else if (row == 6){
                    column = 1;
                }
            }else if (keys & KEY_UP){
                row--;
                if (row == 0){
                    row = 6;
                    column = 1;
                }
            }else if (keys & KEY_LEFT){
                if (row != 6){
                    column = (uint8_t)(column == 1 ? 0x11 : column - 2);
                }
            }else if (keys & KEY_RIGHT){
                if (row != 6){
                    column = (uint8_t)(column == 0x11 ? 1 : column + 2);
                }
            }else if (keys & KEY_START){
                done = true;
                more = false;
            }else if (keys & KEY_SELECT){
                ram(wAlphabetCase) ^= 1;
                page();
            }else if (keys & KEY_B){
                if (!name.empty()){
                    name.pop_back();
                }
                more = false;
            }else if (keys & KEY_A){
                if (row == 5 && column == 0x11){
                    done = true;
                }else if (row == 6 && column == 1){
                    ram(wAlphabetCase) ^= 1;
                    page();
                    continue;
                }else if ((int)name.size() < most){
                    name.push_back(tile_at(column + 1, 3 + row * 2));
                }
                more = false;
            }
        }
    }
    set_bit(wStatusFlags5, "BIT_NO_TEXT_DELAY", false);
    ram(wStringBuffer) = 0x50;
    copy_name(wStringBuffer, name, 11);
    if (!name.empty()){
        copy_name(address, name, 11);
    }
    delay(6);
    show_tiles(before);
}


// ---------------------------------------------------------------------------
//  The options
// ---------------------------------------------------------------------------

void Game::options(){
    uint8_t& choice = ram(wOptions);
    if (m_source.yellow()){
        //  One page with "<" and ">" for each line.
        frame_box(0, 0, 19, 17);
        write(2, 2, "TEXT SPEED :");
        write(2, 4, "ANIMATION  :");
        write(2, 6, "BATTLESTYLE:");
        write(2, 8, "SOUND:");
        write(2, 10, "PRINT:");
        write(2, 16, "CANCEL");
        int line = 0;
        const auto draw = [&]{
            const int speed = choice & 7;
            write(14, 2, speed == 1 ? "FAST" : speed == 5 ? "SLOW" : "MID ");
            write(14, 4, choice & 0x80 ? "OFF" : "ON ");
            write(14, 6, choice & 0x40 ? "SET  " : "SHIFT");
            write(8, 8, (choice >> 4 & 3) == 0 ? "MONO     " : "EARPHONE" + std::to_string(choice >> 4 & 3));
            write(8, 10, "NORMAL  ");
            for (int y = 1; y < 17; y++){
                tile(1, y, y == 2 + line * 2 ? CURSOR : BLANK);
            }
            ram(wOptionsCursorLocation) = (uint8_t)line;
        };
        draw();
        delay(3);
        for (;;){
            frame();
            joypad_slowly();
            const uint8_t keys = ram(hJoy5);
            if (keys & (KEY_START | KEY_B)){
                return;
            }
            if (keys == KEY_DOWN){
                line = line == 7 ? 0 : line == 4 ? 7 : line + 1;
            }else if (keys == KEY_UP){
                line = line == 7 ? 4 : line == 0 ? 7 : line - 1;
            }else if (keys & (KEY_LEFT | KEY_RIGHT)){
                const bool right = (keys & KEY_RIGHT) != 0;
                switch (line){
                case 0:{
                    const int speed = choice & 7;
                    const int next = right ? (speed == 1 ? 3 : speed == 5 ? 1 : 5) : (speed == 1 ? 5 : speed == 5 ? 3 : 1);
                    choice = (uint8_t)((choice & ~7) | next);
                    break;
                }
                case 1: choice ^= 0x80; break;
                case 2: choice ^= 0x40; break;
                case 3: choice = (uint8_t)((choice & 0xcf) | (((choice >> 4) + (right ? 1 : 3)) & 3) << 4); break;
                default: break;
                }
            }else if (line == 7 && (keys & KEY_A)){
                return;
            }
            draw();
            delay(3);
        }
    }

    clear(0, 0, 19, 17);
    for (int top = 0; top < 15; top += 5){
        frame_box(0, top, 19, top + 4);
    }
    write(1, 1, "TEXT SPEED");
    write(1, 3, " FAST  MEDIUM SLOW");
    write(1, 6, "BATTLE ANIMATION");
    write(1, 8, " ON       OFF");
    write(1, 11, "BATTLE STYLE");
    write(1, 13, " SHIFT    SET");
    write(2, 16, "CANCEL");
    int place[4] = {
        (choice & 0x0f) == 1 ? 1 : (choice & 0x0f) == 5 ? 14 : 7,
        choice & 0x80 ? 10 : 1, choice & 0x40 ? 10 : 1, 1,
    };
    const int rows[4] = {3, 8, 13, 16};
    int row = 0;
    for (;;){
        for (int r = 0; r < 4; r++){
            for (const int x : {1, 7, 10, 14}){
                if (r == 3 && x != 1){
                    break;
                }
                const uint8_t now = tile_at(x, rows[r]);
                if (x == place[r]){
                    tile(x, rows[r], r == row ? CURSOR : LEFT_CURSOR);
                }else if (now == CURSOR || now == LEFT_CURSOR){
                    tile(x, rows[r], BLANK);
                }
            }
        }
        choice = (uint8_t)(
            (place[0] == 1 ? 1 : place[0] == 7 ? 3 : 5) | (place[1] == 10 ? 0x80 : 0) | (place[2] == 10 ? 0x40 : 0)
        );
        do{
            frame();
            joypad_slowly();
        }while (!(ram(hJoy5) & ~KEY_SELECT));
        const uint8_t keys = ram(hJoy5);
        if ((keys & (KEY_B | KEY_START)) || ((keys & KEY_A) && row == 3)){
            return;
        }
        if (keys & KEY_A){
            continue;
        }
        if (keys & KEY_DOWN){
            row = (row + 1) % 4;
        }else if (keys & KEY_UP){
            row = (row + 3) % 4;
        }else if (row == 0){
            if (keys & KEY_LEFT){
                place[0] = place[0] == 14 ? 7 : 1;
            }else{
                place[0] = place[0] == 1 ? 7 : 14;
            }
        }else if (row < 3){
            place[row] = place[row] == 1 ? 10 : 1;
        }
    }
}


// ---------------------------------------------------------------------------
//  The saved game
// ---------------------------------------------------------------------------

namespace{

struct Part{
    int from;
    int to;
    int saved;
};

}

bool Game::has_save(){
    const size_t at = (size_t)0x2000 + (size_t)(sPlayerName - 0xa000);
    for (size_t c = 0; c < 11; c++){
        if ((*m_save)[at + c] == 0x50){
            return true;
        }
    }
    return false;
}
void Game::write_save(){
    //  The first moment of the game's clock stops for it.
    std::vector<uint8_t> save(*m_save);
    const auto bank = [&](int address) -> uint8_t&{ return save[(size_t)0x2000 + (size_t)(address - 0xa000)]; };
    const Part parts[] = {
        {wPlayerName, wPlayerName + 11, sPlayerName},
        {wMainDataStart, wMainDataEnd, sMainData},
        {wSpriteDataStart, wSpriteDataEnd, sSpriteData},
        {wPartyDataStart, wPartyDataEnd, sPartyData},
        {wBoxDataStart, wBoxDataEnd, sCurBoxData},
    };
    ram(wLastBlackoutMap) = ram(wLastBlackoutMap);
    for (const Part& part : parts){
        for (int at = part.from; at < part.to; at++){
            bank(part.saved + at - part.from) = ram(at);
        }
    }
    int sum = 0;
    for (int at = sPlayerName; at < sMainDataCheckSum; at++){
        sum += bank(at);
    }
    bank(sMainDataCheckSum) = (uint8_t)~sum;
    m_save = std::make_shared<const std::vector<uint8_t>>(std::move(save));
    note("The game is saved");
}
bool Game::read_save(){
    const auto bank = [&](int address){ return (*m_save)[(size_t)0x2000 + (size_t)(address - 0xa000)]; };
    int sum = 0;
    for (int at = sPlayerName; at < sMainDataCheckSum; at++){
        sum += bank(at);
    }
    if (bank(sMainDataCheckSum) != (uint8_t)~sum){
        print("_FileDataDestroyedText");
        delay(100);
        return false;
    }
    const Part parts[] = {
        {wPlayerName, wPlayerName + 11, sPlayerName},
        {wMainDataStart, wMainDataEnd, sMainData},
        {wSpriteDataStart, wSpriteDataEnd, sSpriteData},
        {wPartyDataStart, wPartyDataEnd, sPartyData},
        {wBoxDataStart, wBoxDataEnd, sCurBoxData},
    };
    for (const Part& part : parts){
        for (int at = part.from; at < part.to; at++){
            ram(at) = bank(part.saved + at - part.from);
        }
    }
    //  The map is not loaded anew: the people stand where they stood.
    ram(wCurMapTileset) |= 0x80;
    return true;
}

bool Game::save_menu(){
    frame_box(4, 0, 19, 9);
    write(5, 2, "PLAYER");
    write_name(12, 2, wPlayerName);
    write(5, 4, "BADGES");
    write(5, 6, "POKeDEX");
    write(5, 8, "TIME");
    write_number(13, 8, ram(wPlayTimeHours), 3);
    write_number(17, 8, ram(wPlayTimeMinutes), 2, true);
    delay(30);
    print("_WouldYouLikeToSaveText");
    if (!two_options(0, 7, "YES", "NO", 4, false)){
        return false;
    }
    if (ram(wSaveFileStatus) != 1 && has_save()){
        const size_t at = (size_t)0x2000 + (size_t)(sMainData + wPlayerID - wMainDataStart - 0xa000);
        if ((*m_save)[at] != ram(wPlayerID) || (*m_save)[at + 1] != ram(wPlayerID + 1)){
            print("_OlderFileWillBeErasedText");
            if (!two_options(0, 7, "YES", "NO", 4, false)){
                return false;
            }
        }
    }
    write_save();
    ram(wSaveFileStatus) = 2;
    clear(1, 13, 18, 16);
    write(1, 14, "Now saving...");
    delay(120);
    print("_GameSavedText");
    delay(90);
    return true;
}


}
}
