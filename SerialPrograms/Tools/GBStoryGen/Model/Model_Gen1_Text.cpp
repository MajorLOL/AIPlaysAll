/*  Game Boy Story Generator: the model of Pokemon Red, Blue and Yellow
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The screen as tiles, the texts letter by letter, and the menus.
 *
 */

#include <algorithm>
#include <stdexcept>
#include "Model_Gen1.h"

namespace GBStoryGen{
namespace Gen1{


namespace{

const int WIDTH = 20;
const int HEIGHT = 18;
const uint8_t BLANK = 0x7f;
const uint8_t CURSOR = 0xed;
const uint8_t LEFT_CURSOR = 0xec;           //  Of a menu under another one
const uint8_t ARROW_DOWN = 0xee;
const uint8_t TIMES = 0xf1;
const uint8_t MONEY = 0xf0;
const uint8_t END = 0x50;
//  How long the arrow under a text is there and gone while it blinks.
const int BLINK = 32;

}


// ---------------------------------------------------------------------------
//  Keys
// ---------------------------------------------------------------------------

//  What is held, and what is new since it was asked the last time.
void Game::joypad(){
    const uint8_t now = ram(hJoyInput);
    const uint8_t last = ram(hJoyLast);
    const uint8_t changed = (uint8_t)(now ^ last);
    ram(hJoyReleased) = (uint8_t)(changed & last);
    ram(hJoyPressed) = (uint8_t)(changed & now);
    ram(hJoyLast) = now;
    if (bit(wStatusFlags5, "BIT_DISABLE_JOYPAD")){
        ram(hJoyHeld) = 0;
        ram(hJoyPressed) = 0;
        ram(hJoyReleased) = 0;
        return;
    }
    const uint8_t heard = (uint8_t)~ram(wJoyIgnore);
    ram(hJoyHeld) = (uint8_t)(now & heard);
    ram(hJoyPressed) = (uint8_t)(ram(hJoyPressed) & heard);
}
//  In menus and texts: a key counts once, then again after half a second.
void Game::joypad_slowly(){
    joypad();
    ram(hJoy5) = ram(hJoy7) ? ram(hJoyHeld) : ram(hJoyPressed);
    if (ram(hJoyPressed)){
        ram(hFrameCounter) = 30;
        return;
    }
    if (ram(hFrameCounter)){
        ram(hJoy5) = 0;
        return;
    }
    if ((ram(hJoyHeld) & (KEY_A | KEY_B)) && !ram(hJoy6)){
        ram(hJoy5) = 0;
    }
    ram(hFrameCounter) = 5;
}


// ---------------------------------------------------------------------------
//  The screen
// ---------------------------------------------------------------------------

//  The part of the map around the player: the player stands on the tiles
//  (8, 8) to (9, 9).
uint8_t* Game::tiles(){
    if (m_own.view_old){
        m_own.view_old = 0;
        const int stride = ram(wCurMapWidth) + 6;
        const int left = ram(wXCoord) - 4;
        const int top = ram(wYCoord) - 4;
        const int bank = ram(wTilesetBank);
        const int blocks = little(wTilesetBlocksPtr);
        for (int y = 0; y < 9; y++){
            for (int x = 0; x < 10; x++){
                const int map_x = left + x + 6;
                const int map_y = top + y + 6;
                const int at = wOverworldMap + (map_y >> 1) * stride + (map_x >> 1);
                const int block = map_x < 0 || map_y < 0 ? 0 : ram(at);
                const int from = blocks + block * 16 + (map_y & 1) * 8 + (map_x & 1) * 2;
                uint8_t* const to = m_ram.data() + wTileMap + y * 2 * WIDTH + x * 2;
                to[0] = m_source.rom(bank, from);
                to[1] = m_source.rom(bank, from + 1);
                to[WIDTH] = m_source.rom(bank, from + 4);
                to[WIDTH + 1] = m_source.rom(bank, from + 5);
            }
        }
    }
    return m_ram.data() + wTileMap;
}
Tiles Game::screen_tiles(){
    Tiles kept;
    std::copy_n(tiles(), kept.size(), kept.begin());
    return kept;
}
void Game::show_tiles(const Tiles& kept){
    m_own.view_old = 0;
    std::copy(kept.begin(), kept.end(), m_ram.begin() + wTileMap);
}
void Game::show_map(){ m_own.view_old = 1; }

void Game::tile(int x, int y, uint8_t value){
    if (x >= 0 && x < WIDTH && y >= 0 && y < HEIGHT){
        tiles()[y * WIDTH + x] = value;
    }
}
uint8_t Game::tile_at(int x, int y){ return tiles()[y * WIDTH + x]; }

void Game::write_bytes(int x, int y, const std::vector<uint8_t>& letters, bool single){
    int at = x;
    for (const uint8_t letter : letters){
        if (letter == END){
            return;
        }
        if (letter == 0x4e){                //  <NEXT>
            at = x;
            y += single ? 1 : 2;
        }else if (letter == 0x54){          //  "POKe" in one letter
            for (const int one : {0x8f, 0x8e, 0x8a, 0xba}){
                tile(at++, y, (uint8_t)one);
            }
        }else{
            tile(at++, y, letter);
        }
    }
}
void Game::write(int x, int y, const std::string& text){ write_bytes(x, y, m_source.letters(text)); }
void Game::write_name(int x, int y, int address){
    for (int c = 0; c < 20 && ram(address + c) != END; c++){
        tile(x + c, y, ram(address + c));
    }
}
void Game::write_number(int x, int y, int value, int digits, bool zeros, bool left){
    std::string text = std::to_string(value);
    if ((int)text.size() < digits && !left){
        text = std::string((size_t)digits - text.size(), zeros ? '0' : ' ') + text;
    }
    write(x, y, text);
}
void Game::write_money(int x, int y, int value){
    const std::string text = std::to_string(value);
    for (int c = 0; c < 7; c++){
        tile(x + c, y, BLANK);
    }
    const int first = x + 7 - (int)text.size();
    tile(first - 1, y, MONEY);
    write(first, y, text);
}
void Game::frame_box(int left, int top, int right, int bottom){
    for (int y = top; y <= bottom; y++){
        for (int x = left; x <= right; x++){
            const bool side = x == left || x == right;
            const bool level = y == top || y == bottom;
            tile(x, y, (uint8_t)(
                level && side ? (y == top ? (x == left ? 0x79 : 0x7b) : (x == left ? 0x7d : 0x7e)) :
                level ? 0x7a : side ? 0x7c : BLANK
            ));
        }
    }
}
void Game::clear(int left, int top, int right, int bottom){
    for (int y = top; y <= bottom; y++){
        for (int x = left; x <= right; x++){
            tile(x, y, BLANK);
        }
    }
}
void Game::money_box(){
    frame_box(11, 0, 19, 2);
    write(13, 0, "MONEY");
    int have = 0;
    for (int b = 0; b < 3; b++){
        have = have * 100 + (ram(wPlayerMoney + b) >> 4) * 10 + (ram(wPlayerMoney + b) & 0x0f);
    }
    write_money(12, 1, have);
}


// ---------------------------------------------------------------------------
//  Texts
// ---------------------------------------------------------------------------

//  A letter takes 1, 3 or 5 frames; A or B held makes it 1.
void Game::letter_delay(){
    if (!m_text_delay || bit(wStatusFlags5, "BIT_NO_TEXT_DELAY")){
        return;
    }
    ram(hFrameCounter) = (uint8_t)(ram(wLetterPrintingDelayFlags) & 1 ? ram(wOptions) & 0x0f : 1);
    do{
        joypad();
        frame();
        if (ram(hJoyHeld) & (KEY_A | KEY_B)){
            return;
        }
    }while (ram(hFrameCounter));
}
void Game::one_letter(uint8_t letter){
    tile(m_text_x++, m_text_y, letter);
    letter_delay();
}

//  Until A or B. The arrow blinks when it is there.
void Game::wait_for_button(){
    const bool arrow = tile_at(18, 16) == ARROW_DOWN;
    for (int count = 1;; count++){
        frame();
        joypad_slowly();
        if (ram(hJoy5) & (KEY_A | KEY_B)){
            return;
        }
        if (arrow && count % BLINK == 0){
            tile(18, 16, count / BLINK % 2 ? BLANK : ARROW_DOWN);
        }
    }
}
void Game::prompt(){
    tile(18, 16, ARROW_DOWN);
    delay(3);
    wait_for_button();
}
void Game::scroll_line(){
    for (int twice = 0; twice < 2; twice++){
        uint8_t* const now = tiles();
        std::copy(now + 14 * WIDTH, now + 17 * WIDTH, now + 13 * WIDTH);
        clear(1, 16, 18, 16);
        delay(5);
    }
}

//  Writes the letters from "address" on, up to their end sign, and leaves
//  "address" behind it (0: the text is over). "kind" 1: of the memory.
void Game::letters(int kind, int bank, int& address){
    const int first_x = m_text_x;
    int line_x = first_x;
    int line_y = m_text_y;
    const auto name = [&](const std::vector<uint8_t>& word){
        for (const uint8_t letter : word){
            if (letter == END){
                break;
            }
            one_letter(letter);
        }
    };
    const auto memory = [&](int from){
        for (int c = 0; c < 20 && ram(from + c) != END; c++){
            one_letter(ram(from + c));
        }
    };
    for (;; address++){
        const uint8_t letter = kind == 1 ? ram(address) : m_source.rom(bank, address);
        switch (letter){
        case END:
            address++;
            return;
        case 0x4e:                          //  <NEXT>
            line_y += ram(hUILayoutFlags) & 4 ? 1 : 2;
            m_text_x = line_x;
            m_text_y = line_y;
            break;
        case 0x4f:                          //  <LINE>
            m_text_x = line_x = 1;
            m_text_y = line_y = 16;
            break;
        case 0x51:                          //  <PARA>
            prompt();
            clear(1, 13, 18, 16);
            delay(20);
            m_text_x = 1;
            m_text_y = 14;
            break;
        case 0x49:                          //  <PAGE>, of the Pokedex
            prompt();
            clear(1, 10, 18, 16);
            delay(20);
            m_text_x = line_x = 1;
            m_text_y = line_y = 11;
            break;
        case 0x55:                          //  <CONT>
        case 0x4b:
            prompt();
            tile(18, 16, BLANK);
            scroll_line();
            m_text_x = 1;
            m_text_y = 16;
            break;
        case 0x4c:                          //  <SCROLL>
            scroll_line();
            m_text_x = 1;
            m_text_y = 16;
            break;
        case 0x57:                          //  <DONE>
            address = 0;
            return;
        case 0x58:                          //  <PROMPT>
            prompt();
            tile(18, 16, BLANK);
            address = 0;
            return;
        case 0x5f:                          //  <DEXEND>
            one_letter(0xe8);
            address = 0;
            return;
        case 0x52: memory(wPlayerName); break;
        case 0x53: memory(wRivalName); break;
        case 0x54: name({0x8f, 0x8e, 0x8a, 0xba}); break;
        case 0x4a: name({0xe1, 0xe2}); break;
        case 0x56: name({0x75, 0x75}); break;
        case 0x5b: name(m_source.letters("PC")); break;
        case 0x5c: name(m_source.letters("TM")); break;
        case 0x5d: name(m_source.letters("TRAINER")); break;
        case 0x5e: name(m_source.letters("ROCKET")); break;
        case 0x59:                          //  <TARGET>
        case 0x5a:{                         //  <USER>
            const bool foe = (ram(hWhoseTurn) != 0) == (letter == 0x5a);
            if (foe){
                name(m_source.letters("Enemy "));
            }
            memory(foe ? wEnemyMonNick : wBattleMonNick);
            break;
        }
        case 0x00:
            throw std::runtime_error("A text without data: " + m_source.name_at(bank, address));
        default:
            one_letter(letter);
            break;
        }
    }
}

void Game::run_text(int bank, int address){
    const int begin = address;
    for (int count = 0; count < 200 && address != 0; count++){
        const uint8_t command = m_source.rom(bank, address++);
        const int word = m_source.rom16(bank, address);
        switch (command){
        case 0x50:
            return;
        case 0x00:
            letters(0, bank, address);
            break;
        case 0x01:{                         //  A name in the memory
            int from = word;
            letters(1, 0, from);
            address += 2;
            break;
        }
        case 0x02:{                         //  Two digits in a byte
            const int size = m_source.rom(bank, address + 2);
            std::string digits;
            for (int c = 0; c < (size & 0x1f); c++){
                digits += (char)('0' + (ram(word + c) >> 4));
                digits += (char)('0' + (ram(word + c) & 0x0f));
            }
            const size_t first = std::min(digits.find_first_not_of('0'), digits.size() - 1);
            if (size & 0x20){
                one_letter(MONEY);
            }
            for (const uint8_t letter : m_source.letters(digits.substr(first))){
                if (letter != END){
                    one_letter(letter);
                }
            }
            address += 3;
            break;
        }
        case 0x03:
            m_text_x = (word - wTileMap) % WIDTH;
            m_text_y = (word - wTileMap) / WIDTH;
            address += 2;
            break;
        case 0x04:{
            const int x = (word - wTileMap) % WIDTH;
            const int y = (word - wTileMap) / WIDTH;
            const int high = m_source.rom(bank, address + 2);
            const int wide = m_source.rom(bank, address + 3);
            frame_box(x, y, x + wide + 1, y + high + 1);
            address += 4;
            break;
        }
        case 0x05:
            m_text_x = 1;
            m_text_y = 16;
            break;
        case 0x06:                          //  A button, with the arrow
            prompt();
            tile(18, 16, BLANK);
            break;
        case 0x07:
            scroll_line();
            m_text_x = 1;
            m_text_y = 16;
            break;
        case 0x08:{
            //  The rest is a script: written by hand under the name of the text.
            //  Or after a first text, which has the name.
            const std::string& own = m_source.name_at(bank, address - 1);
            const std::string& script = own.empty() ? m_source.name_at(bank, begin) : own;
            const auto found = m_texts.find(script);
            if (found != m_texts.end()){
                found->second();
            }else{
                note("Text with a script that the model does not have: " + script);
            }
            return;
        }
        case 0x09:{
            const int size = m_source.rom(bank, address + 2);
            int value = 0;
            for (int c = 0; c < (size >> 4 & 7); c++){
                value = value * 256 + ram(word + c);
            }
            for (const uint8_t letter : m_source.letters(std::to_string(value))){
                if (letter != END){
                    one_letter(letter);
                }
            }
            address += 3;
            break;
        }
        case 0x0a:
            for (int c = 0; c < 30; c++){
                frame();
                joypad();
                if (ram(hJoyHeld) & (KEY_A | KEY_B)){
                    break;
                }
            }
            break;
        case 0x0c:{
            const int dots = m_source.rom(bank, address++);
            for (int c = 0; c < dots; c++){
                tile(m_text_x++, m_text_y, 0x75);
                delay(10);
            }
            break;
        }
        case 0x0d:
            wait_for_button();
            break;
        case 0x17:
            run_text(m_source.rom(bank, address + 2), word);
            address += 3;
            break;
        default:                            //  A sound
            if (command < 0x17){
                frames(20);
                break;
            }
            throw std::runtime_error("A text with an unknown sign: " + m_source.name_at(bank, address - 1));
        }
    }
}

void Game::print_text(Label from){
    frame_box(0, 12, 19, 17);
    delay(3);
    m_text_x = 1;
    m_text_y = 14;
    run_text(from.bank, from.address);
}
void Game::print(const char* label){
    frame_box(0, 12, 19, 17);
    delay(3);
    m_text_x = 1;
    m_text_y = 14;
    print_more(label);
}
void Game::print_more(const char* label){
    const std::string plain(label);
    //  The texts of the program itself are only there with the "_" before
    //  their names, without the few signs that lead to them.
    const Label from = m_source.label(m_source.has("_" + plain) ? "_" + plain : plain);
    run_text(from.bank, from.address);
}


// ---------------------------------------------------------------------------
//  Menus
// ---------------------------------------------------------------------------

void Game::place_cursor(){
    const int step = ram(hUILayoutFlags) & 2 ? 1 : 2;
    const int x = ram(wTopMenuItemX);
    const int top = ram(wTopMenuItemY);
    const int old_y = top + ram(wLastMenuItem) * step;
    if (old_y < HEIGHT && tile_at(x, old_y) == CURSOR){
        tile(x, old_y, ram(wTileBehindCursor));
    }
    const int y = top + ram(wCurrentMenuItem) * step;
    if (y >= HEIGHT){
        return;
    }
    if (tile_at(x, y) != CURSOR){
        ram(wTileBehindCursor) = tile_at(x, y);
    }
    tile(x, y, CURSOR);
    set_little(wMenuCursorLocation, wTileMap + y * WIDTH + x);
    ram(wLastMenuItem) = ram(wCurrentMenuItem);
}
void Game::menu_at(int x, int y, int last, int current, int keys){
    ram(wTopMenuItemX) = (uint8_t)x;
    ram(wTopMenuItemY) = (uint8_t)y;
    ram(wMaxMenuItem) = (uint8_t)last;
    ram(wCurrentMenuItem) = (uint8_t)current;
    ram(wLastMenuItem) = (uint8_t)current;
    ram(wMenuWatchedKeys) = (uint8_t)keys;
}
int Game::menu(){
    ram(wPartyMenuAnimMonEnabled) = 0;
    int count = 0;
    const bool more = tile_at(18, 11) == ARROW_DOWN;
    for (;;){
        place_cursor();
        delay(3);
        do{
            frame();
            joypad_slowly();
            if (more && ++count % BLINK == 0){
                tile(18, 11, count / BLINK % 2 ? BLANK : ARROW_DOWN);
            }
        }while (!ram(hJoy5));
        const uint8_t keys = ram(hJoy5);
        bool out_of_bounds = false;
        ram(wCheckFor180DegreeTurn) = 0;
        if (keys & KEY_UP){
            if (ram(wCurrentMenuItem) > 0){
                ram(wCurrentMenuItem)--;
            }else if (ram(wMenuWrappingEnabled)){
                ram(wCurrentMenuItem) = ram(wMaxMenuItem);
            }else{
                out_of_bounds = ram(wMenuWatchMovingOutOfBounds) != 0;
            }
        }else if (keys & KEY_DOWN){
            if (ram(wCurrentMenuItem) < ram(wMaxMenuItem)){
                ram(wCurrentMenuItem)++;
            }else if (ram(wMenuWrappingEnabled)){
                ram(wCurrentMenuItem) = 0;
            }else{
                out_of_bounds = ram(wMenuWatchMovingOutOfBounds) != 0;
            }
        }
        if (out_of_bounds || (keys & ram(wMenuWatchedKeys))){
            ram(wMenuWrappingEnabled) = 0;
            return keys;
        }
    }
}

bool Game::two_options(int x, int y, const char* first, const char* second, int width, bool blank, int start){
    const Tiles before = screen_tiles();
    menu_at(x + 1, y + (blank ? 2 : 1), 1, start, KEY_A | KEY_B);
    ram(wMenuWatchMovingOutOfBounds) = 0;
    frame_box(x, y, x + width + 1, y + (blank ? 5 : 4));
    write(x + 2, y + (blank ? 2 : 1), first);
    write(x + 2, y + (blank ? 4 : 3), second);
    const int keys = menu();
    const bool is_first = !(keys & KEY_B) && ram(wCurrentMenuItem) == 0;
    ram(wCurrentMenuItem) = is_first ? 0 : 1;
    ram(wChosenMenuItem) = ram(wCurrentMenuItem);
    delay(15);
    show_tiles(before);
    return is_first;
}
bool Game::yes(){ return two_options(14, 7, "YES", "NO", 4, false); }

//  The box with four lines: names, with the numbers or prices below them.
int Game::list_menu(int pointer, ListKind kind, bool with_prices, int* scroll, int* current){
    int from = scroll ? *scroll : 0;
    const int count = ram(pointer);
    const int size = kind == LIST_ITEMS ? 2 : 1;
    ram(wListMenuID) = (uint8_t)kind;
    set_little(wListPointer, pointer);
    ram(wListCount) = (uint8_t)count;
    ram(wPrintItemPrices) = with_prices ? 1 : 0;
    ram(hJoy7) = 1;
    ram(wMenuItemToSwap) = 0;
    frame_box(4, 2, 19, 12);
    menu_at(5, 4, std::min(count, 2), std::min(current ? *current : 0, std::min(count, 2)), KEY_A | KEY_B | KEY_SELECT);
    delay(10);
    int chosen = -1;
    for (;;){
        from = std::min(from, std::max(0, count - 2));
        ram(wListScrollOffset) = (uint8_t)from;
        clear(5, 3, 18, 11);
        bool end = false;
        for (int line = 0; line < 4 && !end; line++){
            const int y = 4 + line * 2;
            const int place = from + line;
            if (place >= count){
                write(6, y, "CANCEL");
                end = true;
                break;
            }
            const int item = ram(pointer + 1 + place * size);
            if (kind == LIST_MOVES){
                write(6, y, move_name(item));
            }else{
                write(6, y, item_name(item));
            }
            if (with_prices){
                write_money(11, y + 1, price_of(item));
            }
            if (kind == LIST_ITEMS && !is_key_item(item)){
                tile(14, y + 1, TIMES);
                write_number(15, y + 1, ram(pointer + 2 + place * size), 2);
            }
            if (ram(wMenuItemToSwap) == place + 1){
                tile(5, y, LEFT_CURSOR);
            }
        }
        if (!end){
            tile(18, 11, ARROW_DOWN);
        }
        delay(3);
        ram(wMenuWatchMovingOutOfBounds) = 1;
        const int keys = menu();
        ram(wMenuWatchMovingOutOfBounds) = 0;
        const int place = from + ram(wCurrentMenuItem);
        if (keys & KEY_A){
            tile(5, 4 + ram(wCurrentMenuItem) * 2, LEFT_CURSOR);
            if (place < count){
                chosen = place;
                ram(wWhichPokemon) = (uint8_t)place;
                ram(wCurListMenuItem) = ram(pointer + 1 + place * size);
                ram(wMaxItemQuantity) = kind == LIST_ITEMS ? ram(pointer + 2 + place * size) : 99;
            }
            break;
        }
        if (keys & KEY_B){
            break;
        }
        if (keys & KEY_SELECT){
            //  Two stacks of the bag change places.
            if (kind != LIST_ITEMS || place >= count){
                continue;
            }
            if (!ram(wMenuItemToSwap)){
                ram(wMenuItemToSwap) = (uint8_t)(place + 1);
                continue;
            }
            const int other = ram(wMenuItemToSwap) - 1;
            for (int b = 0; b < 2; b++){
                std::swap(ram(pointer + 1 + place * 2 + b), ram(pointer + 1 + other * 2 + b));
            }
            ram(wMenuItemToSwap) = 0;
            continue;
        }
        if (keys & KEY_DOWN){
            if (from + 3 <= count){
                from++;
            }
        }else if (keys & KEY_UP){
            if (from > 0){
                from--;
            }
        }
    }
    ram(hJoy7) = 0;
    if (scroll){
        *scroll = from;
    }
    if (current){
        *current = ram(wCurrentMenuItem);
    }
    return chosen;
}

bool Game::ask_quantity(bool priced, int most, int price){
    const int left = priced ? 7 : 15;
    frame_box(left, 9, 19, 11);
    ram(wMaxItemQuantity) = (uint8_t)most;
    ram(wItemQuantity) = 1;
    ram(hJoy7) = 1;
    bool sure = false;
    for (;;){
        tile(left + 1, 10, TIMES);
        write_number(left + 2, 10, ram(wItemQuantity), 2, true);
        if (priced){
            write_money(12, 10, ram(wItemQuantity) * price);
        }
        delay(3);
        do{
            frame();
            joypad_slowly();
        }while (!(ram(hJoy5) & (KEY_A | KEY_B | KEY_UP | KEY_DOWN)));
        const uint8_t keys = ram(hJoy5);
        if (keys & KEY_A){
            sure = true;
            break;
        }
        if (keys & KEY_B){
            break;
        }
        uint8_t& count = ram(wItemQuantity);
        if (keys & KEY_UP){
            count = (uint8_t)(count >= most ? 1 : count + 1);
        }else{
            count = (uint8_t)(count <= 1 ? most : count - 1);
        }
    }
    ram(hJoy7) = 0;
    return sure;
}


}
}
