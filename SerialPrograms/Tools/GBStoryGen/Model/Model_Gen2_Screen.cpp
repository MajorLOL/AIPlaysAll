/*  Game Boy Story Generator: the model of Gold, Silver, Crystal: boxes, texts, menus
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The tiles of the map lie below, what is written lies in m_cells above them.
 *  wTilemap is put together of both when somebody reads it.
 *
 */

#include <algorithm>
#include "Model_Gen2_Game.h"

namespace GBStoryGen{
namespace Gen2{


namespace{

const int ARROW_DOWN = 0xee;
const int CURSOR = 0xed;
const int CURSOR_HOLLOW = 0xec;
const int BLANK = 0x7f;

}


void Game::compose(){
    m_dirty = false;
    //  The map: blocks of 4 x 4 tiles, two places of the map wide.
    const bool shows_map = m_kept.on_map != 0 && m_kept.map >= 0 && m_at.wTilemap != 0;
    const Tileset* const tiles = shows_map ? &m_data->tilesets[(size_t)get(m_at.wMapTileset)] : nullptr;
    const int left = player_x() - 4;
    const int top = player_y() - 4;
    for (int y = 0; y < 18; y++){
        for (int x = 0; x < 20; x++){
            const int16_t cell = m_cells[(size_t)(y * 20 + x)];
            int tile = cell;
            if (cell < 0){
                tile = BLANK;
                if (tiles != nullptr){
                    const int map_x = left + x / 2;
                    const int map_y = top + y / 2;
                    int block = get(block_place(map_x, map_y));
                    block = block == 0 ? get(m_at.wMapBorderBlock) : block;
                    const size_t at = (size_t)block * 16 + (size_t)(((map_y & 1) * 2 + (y & 1)) * 4 + (map_x & 1) * 2 + (x & 1));
                    tile = at < tiles->tiles.size() ? tiles->tiles[at] : BLANK;
                }
            }
            set(m_at.wTilemap + y * 20 + x, tile);
        }
    }
}

void Game::put(int x, int y, int tile){
    if (x >= 0 && x < 20 && y >= 0 && y < 18){
        m_cells[(size_t)(y * 20 + x)] = (int16_t)tile;
        m_dirty = true;
    }
}
void Game::clear_area(int x, int y, int width, int height, int tile){
    for (int row = y; row < y + height; row++){
        for (int column = x; column < x + width; column++){
            put(column, row, tile);
        }
    }
}
void Game::box(int left, int top, int right, int bottom){
    clear_area(left, top, right - left + 1, bottom - top + 1);
    for (int x = left + 1; x < right; x++){
        put(x, top, 0x7a);
        put(x, bottom, 0x7a);
    }
    for (int y = top + 1; y < bottom; y++){
        put(left, y, 0x7c);
        put(right, y, 0x7c);
    }
    put(left, top, 0x79);
    put(right, top, 0x7b);
    put(left, bottom, 0x7d);
    put(right, bottom, 0x7e);
}
//  Returns where it ends.
int Game::write(int x, int y, const std::string& text){
    int column = x;
    for (const uint8_t letter : m_data->encode(text)){
        if (letter == 0x50){
            break;
        }
        put(column++, y, letter);
    }
    return column;
}
void Game::write_number(int x, int y, int64_t value, int digits, bool zeros){
    std::string text = std::to_string(value);
    while ((int)text.size() < digits){
        text = (zeros ? "0" : " ") + text;
    }
    write(x, y, text);
}

void Game::open_text(){
    window_on();
    m_text_open = true;
    text_box();
}
void Game::close_text(){
    m_text_open = false;
    m_cells.fill(-1);
    m_dirty = true;
    window_off();
}


//
//  Texts
//

std::string Game::filled(const std::string& text) const{
    std::string ret;
    size_t c = 0;
    while (c < text.size()){
        if (text[c] != '<'){
            ret += text[c++];
            continue;
        }
        const size_t close = text.find('>', c);
        const std::string special = close == std::string::npos ? "" : text.substr(c, close - c + 1);
        if (special == "<PLAYER>" || special == "<PLAY_G>"){
            ret += player_name();
        }else if (special == "<RIVAL>"){
            ret += word(m_at.wRivalName, 8);
        }else if (special == "<MOM>"){
            ret += word(m_at.wMomsName, 8);
        }else if (special == "<RED>"){
            ret += word(m_at.wRedsName, 8);
        }else if (special == "<USER>" || special == "<TARGET>"){
            const bool enemy = (special == "<USER>") == m_enemy_turn;
            ret += enemy ? "Enemy " + word(m_at.wEnemyMonNickname, 11) : word(m_at.wBattleMonNickname, 11);
        }else if (special == "<ENEMY>"){
            ret += m_foe_name;
        }else{
            ret += text[c++];
            continue;
        }
        c = close + 1;
    }
    return ret;
}

std::string Game::words_of(const std::string& label) const{
    const int line = text().find(label);
    return line < 0 ? "?" : words_of(line);
}
std::string Game::words_of(int line, int depth) const{
    std::string ret;
    const auto quoted = [&](int number){
        std::string words;
        for (const std::string& one : text().arguments(number)){
            words += filled(Asm::unquote(one));
        }
        const size_t end = words.find('@');
        return end == std::string::npos ? words : words.substr(0, end);
    };
    for (int c = line; c >= 0 && c < text().size() && depth < 4; c++){
        const std::string_view word = text().line(c).word;
        const std::vector<std::string> arguments = text().arguments(c);
        if (word == "text"){
            ret += quoted(c);
        }else if (word == "line" || word == "next"){
            ret += "\n" + quoted(c);
        }else if (word == "cont"){
            ret += "\v" + quoted(c);
        }else if (word == "para"){
            ret += "\f" + quoted(c);
        }else if (word == "text_start"){
            continue;
        }else if (word == "text_low"){
            ret += "\n";
        }else if (word == "text_far"){
            ret += words_of(text().find(arguments[0]), depth + 1);
        }else if (word == "text_ram" || word == "text_buffer"){
            const uint16_t place = word == "text_ram" ? text().address(arguments[0]) : m_at.wStringBuffer3;
            ret += this->word(place, 16);
        }else if (word == "text_decimal"){
            ret += std::to_string(big((int)value(arguments[0]), (int)value(arguments[1])));
        }else if (word == "text_promptbutton"){
            ret += '\x0e';
        }else if (word == "text_waitbutton"){
            ret += '\x0f';
        }else if (word == "text_pause" || word.substr(0, 6) == "sound_"){
            ret += '\x05';
        }else if (word == "text_dots"){
            for (int dot = 0; dot < (int)value(arguments[0]); dot++){
                ret += "…";
            }
        }else if (word == "text_today"){
            const char* const DAYS[] = {"SUN", "MON", "TUES", "WEDNES", "THURS", "FRI", "SATUR"};
            ret += std::string(DAYS[get(m_at.wCurDay) % 7]) + "DAY";
        }else if (word == "prompt"){
            return ret + "\r";
        }else{
            //  done, text_end; or machine code, whose text is not known.
            break;
        }
    }
    return ret;
}

Task<void> Game::letters(std::string words){
    for (const uint8_t letter : m_data->encode(words)){
        put(m_text_x++, m_text_y, letter);
        //  (A held A or B makes it fast.)
        poll();
        const int wait = (m_kept.down & (A | B)) != 0 ? 1 : std::max(1, get(m_at.wOptions) & 7);
        if ((get(m_at.wOptions) & 0x10) != 0 || wait <= 1){
            co_await one_frame();
            continue;
        }
        for (int c = 0; c < wait; c++){
            co_await one_frame();
            poll();
            if ((m_kept.down & (A | B)) != 0){
                break;
            }
        }
    }
}

Task<void> Game::wait_button(bool arrow){
    int blink = 0;
    while (true){
        if (arrow){
            put(18, 17, blink++ / 16 % 2 == 0 ? ARROW_DOWN : 0x7a);
        }
        co_await one_frame();
        poll_repeating();
        if (pressed(A | B)){
            break;
        }
    }
    if (arrow){
        put(18, 17, 0x7a);
    }
}

Task<void> Game::print(std::string words, bool new_box){
    if (!m_text_open){
        window_on();
        m_text_open = true;
    }
    if (new_box){
        text_box();
    }
    m_text_x = 1;
    m_text_y = 14;
    if (m_trace != nullptr){
        std::string shown;
        for (const char letter : words){
            shown += letter == '\n' || letter == '\v' || letter == '\f' ? ' ' : letter < ' ' && letter > 0 ? '~' : letter;
        }
        tell("text: " + shown.substr(0, 160));
    }
    std::string run;
    size_t c = 0;
    while (c <= words.size()){
        const char letter = c < words.size() ? words[c] : '\0';
        c++;
        if (letter < 0 || letter >= ' '){
            run += letter;
            continue;
        }
        if (!run.empty()){
            co_await letters(run);
            run.clear();
        }
        switch (letter){
        case '\n':
            m_text_x = 1;
            m_text_y = 16;
            break;
        case '\v':
            co_await wait_button(true);
            //  The box scrolls by two lines.
            for (int x = 1; x < 19; x++){
                put(x, 14, m_cells[(size_t)(16 * 20 + x)]);
                put(x, 16, BLANK);
            }
            co_await Frames{10};
            m_text_x = 1;
            m_text_y = 16;
            break;
        case '\f':
            co_await wait_button(true);
            clear_area(1, 13, 18, 4);
            co_await Frames{20};
            m_text_x = 1;
            m_text_y = 14;
            break;
        case '\r':
            co_await wait_button(true);
            break;
        case '\x0e':
            co_await wait_button(true);
            break;
        case '\x0f':
            co_await wait_button(false);
            break;
        case '\x05':
            co_await Frames{30};
            break;
        default:
            break;
        }
    }
}
Task<void> Game::print_label(std::string label){
    co_await print(words_of(label));
}
Task<void> Game::say(std::string words){
    const bool open = m_text_open;
    if (!open){
        open_text();
    }
    co_await print(words);
    if (words.empty() || words.back() != '\r'){
        co_await wait_button(false);
    }
    if (!open){
        close_text();
    }
}


//
//  Menus
//

void Game::place_cursor(const Cursor& cursor, int tile){
    put(cursor.x + (cursor.col - 1) * cursor.across, cursor.y + (cursor.row - 1) * cursor.down, tile);
}
void Game::set_cursor(const Cursor& cursor){
    set(m_at.w2DMenuCursorInitY, cursor.y);
    set(m_at.w2DMenuCursorInitX, cursor.x);
    set(m_at.w2DMenuNumRows, cursor.rows);
    set(m_at.w2DMenuNumCols, cursor.cols);
    set(m_at.w2DMenuFlags1, cursor.flags);
    set(m_at.w2DMenuFlags2, 0);
    set(m_at.w2DMenuCursorOffsets, cursor.down << 4 | cursor.across);
    set(m_at.wMenuJoypadFilter, cursor.filter);
    set(m_at.wMenuCursorY, cursor.row);
    set(m_at.wMenuCursorX, cursor.col);
}
Task<int> Game::choose(Cursor& cursor){
    set_cursor(cursor);
    place_cursor(cursor, CURSOR);
    while (true){
        co_await one_frame();
        poll_repeating();
        const int before_row = cursor.row;
        const int before_col = cursor.col;
        if (pressed(A | B | SELECT | START)){
            const int button = m_kept.pressed & cursor.filter & (A | B | SELECT | START);
            if (button != 0){
                co_return button & -button;
            }
            continue;
        }
        bool over = false;
        if (pressed(PAD_RIGHT)){
            if (cursor.col < cursor.cols){
                cursor.col++;
            }else if ((cursor.flags & MENU_WRAP_ACROSS) != 0){
                cursor.col = 1;
            }else{
                over = (cursor.flags & MENU_LEFT_RIGHT) != 0;
            }
        }else if (pressed(PAD_LEFT)){
            if (cursor.col > 1){
                cursor.col--;
            }else if ((cursor.flags & MENU_WRAP_ACROSS) != 0){
                cursor.col = cursor.cols;
            }else{
                over = (cursor.flags & MENU_LEFT_RIGHT) != 0;
            }
        }else if (pressed(PAD_UP)){
            if (cursor.row > 1){
                cursor.row--;
            }else if ((cursor.flags & MENU_WRAP) != 0){
                cursor.row = cursor.rows;
            }else{
                over = (cursor.flags & MENU_EXIT_UP) != 0;
            }
        }else if (pressed(PAD_DOWN)){
            if (cursor.row < cursor.rows){
                cursor.row++;
            }else if ((cursor.flags & MENU_WRAP) != 0){
                cursor.row = 1;
            }else{
                over = (cursor.flags & MENU_EXIT_DOWN) != 0;
            }
        }
        if (over){
            co_return m_kept.pressed & 0xf0;
        }
        if (cursor.row != before_row || cursor.col != before_col){
            put(cursor.x + (before_col - 1) * cursor.across, cursor.y + (before_row - 1) * cursor.down, BLANK);
            place_cursor(cursor, CURSOR);
            set(m_at.wMenuCursorY, cursor.row);
            set(m_at.wMenuCursorX, cursor.col);
        }
    }
}

Task<int> Game::column(int left, int top, int right, int bottom, std::vector<std::string> entries, int first, bool back, bool wrap, int step){
    const Cells below = m_cells;
    box(left, top, right, bottom);
    //  STATICMENU_NO_TOP_SPACING: a box that is just high enough for them.
    const int above = bottom - top - 1 < step * (int)entries.size() ? 1 : 2;
    const int chosen = co_await column_in(left + 1, top + above, std::move(entries), first, back, wrap, step);
    m_cells = below;
    m_dirty = true;
    co_return chosen;
}
Task<int> Game::column_in(int x, int y, std::vector<std::string> entries, int first, bool back, bool wrap, int step){
    Cursor cursor;
    cursor.x = x;
    cursor.y = y;
    cursor.rows = (int)entries.size();
    cursor.down = step;
    cursor.row = std::clamp(first, 1, std::max(1, cursor.rows));
    cursor.flags = wrap ? MENU_WRAP : 0;
    cursor.filter = back ? A | B : A;
    for (int c = 0; c < cursor.rows; c++){
        write(cursor.x + 1, cursor.y + c * step, entries[(size_t)c]);
    }
    const int button = co_await choose(cursor);
    place_cursor(cursor, CURSOR_HOLLOW);
    co_return button == A ? cursor.row : 0;
}
Task<bool> Game::yes_no(int left, int top){
    const int answer = co_await column(left, top, left + 5, top + 4, {"YES", "NO"}, 1, true, false, 2);
    co_await Frames{15};
    co_return answer == 1;
}
Task<bool> Game::ask(std::string words){
    const bool open = m_text_open;
    if (!open){
        open_text();
    }
    co_await print(words);
    const bool yes = co_await yes_no();
    if (!open){
        close_text();
    }
    co_return yes;
}

Task<int> Game::scroll(List& list, int& button){
    while (true){
        list.row = std::max(1, list.row);
        //  The list got shorter since.
        if (list.offset + list.rows > list.count + 1){
            list.offset = std::max(0, list.count + 1 - list.rows);
        }
        Cursor cursor;
        cursor.x = list.x;
        cursor.y = list.y;
        cursor.rows = std::min(list.rows, list.count + 1);
        cursor.row = std::min(list.row, cursor.rows);
        cursor.flags = MENU_EXIT_UP | MENU_EXIT_DOWN | (list.left_right ? MENU_LEFT_RIGHT : 0);
        cursor.filter = list.filter;
        for (int c = 0; c < list.rows; c++){
            clear_area(list.x, list.y + 2 * c, list.right - list.x, 1);
            clear_area(list.x, list.y + 2 * c + 1, list.right - list.x, c + 1 < list.rows ? 1 : 0);
        }
        for (int c = 0; c < list.rows; c++){
            const int entry = list.offset + c;
            if (entry == list.count){
                write(list.x + 1, list.y + 2 * c, "CANCEL");
            }else if (entry < list.count){
                list.draw(entry, list.x + 1, list.y + 2 * c);
            }
        }
        set(m_at.wScrollingMenuListSize, list.count);
        if (list.machines){
            //  (They have a menu of their own that keeps its place elsewhere.)
            set(m_at.wTMHMPocketScrollPosition, list.offset);
        }else{
            set(m_at.wMenuScrollPosition, list.offset);
        }
        set(m_at.wMenuData_ScrollingMenuItemFormat, list.format);
        set16(m_at.wMenuData_ItemsPointerAddr, list.pointer);
        if (list.under){
            list.under(std::min(list.offset + cursor.row - 1, list.count));
        }
        //  The words below change with every entry: one step at a time.
        const int before = cursor.row;
        set(m_at.hInMenu, 1);
        set_cursor(cursor);
        place_cursor(cursor, CURSOR);
        int ended = 0;
        while (ended == 0){
            co_await one_frame();
            poll_repeating();
            const int buttons = m_kept.pressed;
            if ((buttons & list.filter & 0x0f) != 0){
                ended = buttons & list.filter & 0x0f;
                ended = ended & -ended;
            }else if ((buttons & (PAD_LEFT | PAD_RIGHT)) != 0 && list.left_right){
                ended = buttons & (PAD_LEFT | PAD_RIGHT);
            }else if ((buttons & PAD_DOWN) != 0){
                ended = PAD_DOWN;
            }else if ((buttons & PAD_UP) != 0){
                ended = PAD_UP;
            }
        }
        list.row = before;
        if (ended == PAD_DOWN){
            if (before < cursor.rows){
                list.row++;
            }else if (list.offset + list.rows <= list.count){
                list.offset++;
            }
            set(m_at.wMenuCursorY, list.row);
            co_await Frames{2};
            continue;
        }
        if (ended == PAD_UP){
            if (before > 1){
                list.row--;
            }else if (list.offset > 0){
                list.offset--;
            }
            set(m_at.wMenuCursorY, list.row);
            co_await Frames{2};
            continue;
        }
        set(m_at.hInMenu, 0);
        place_cursor(cursor, CURSOR_HOLLOW);
        button = ended;
        co_return list.offset + list.row - 1;
    }
}

Task<int> Game::quantity(int left, int top, int most, int price, int box_right){
    const Cells below = m_cells;
    int value = 1;
    int answer = -1;
    set(m_at.wItemQuantity, most);
    while (answer < 0){
        box(left, top, box_right, top + 2);
        put(left + 1, top + 1, 0xf1);
        write_number(left + 2, top + 1, value, 2, true);
        if (price > 0){
            const std::string sum = std::to_string(price * value);
            write(box_right - 1 - (int)sum.size(), top + 1, "¥" + sum);
        }
        set(m_at.wItemQuantityChange, value);
        co_await one_frame();
        set(m_at.hInMenu, 1);
        poll_repeating();
        if (pressed(B)){
            answer = 0;
        }else if (pressed(A)){
            answer = value;
        }else if (pressed(PAD_DOWN)){
            value = value > 1 ? value - 1 : most;
        }else if (pressed(PAD_UP)){
            value = value < most ? value + 1 : 1;
        }else if (pressed(PAD_LEFT)){
            value = std::max(1, value - 10);
        }else if (pressed(PAD_RIGHT)){
            value = std::min(most, value + 10);
        }
    }
    set(m_at.hInMenu, 0);
    m_cells = below;
    m_dirty = true;
    co_return answer;
}


//
//  The letters for a name
//

Task<std::string> Game::naming_screen(std::string question, int most){
    const Cells below = m_cells;
    //  Its cursor is a picture with an entry of its own in the memory.
    const int cursor = m_at.wTilemap != 0 ? text().address("wSpriteAnim1") : 0;
    const std::vector<std::string> rows[2] = {
        [&]{ std::vector<std::string> ret; for (int c = text().find("NameInputUpper"); text().line(c).word == "db"; c++){ ret.push_back(Asm::unquote(text().line(c).rest)); } return ret; }(),
        [&]{ std::vector<std::string> ret; for (int c = text().find("NameInputLower"); text().line(c).word == "db"; c++){ ret.push_back(Asm::unquote(text().line(c).rest)); } return ret; }(),
    };
    int kind = 0;
    int row = 0;
    int column = 0;
    std::vector<uint8_t> name;
    set(m_at.wNamingScreenMaxNameLength, most);
    set16(m_at.wNamingScreenCursorObjectPointer, cursor);
    set(m_at.hInMenu, 1);
    clear_area(0, 0, 20, 18, 0x60);
    clear_area(1, 1, 18, 6);
    write(5, 2, question);
    bool ended = false;
    while (!ended){
        clear_area(1, 8, 18, 7);
        clear_area(1, 16, 18, 1);
        for (size_t c = 0; c < rows[kind].size() && c < 5; c++){
            write(2, 8 + 2 * (int)c, rows[kind][c]);
        }
        clear_area(5, 6, most, 1, 0xeb);
        for (int c = 0; c < most; c++){
            put(5 + c, 6, c < (int)name.size() ? name[(size_t)c] : c == (int)name.size() ? 0xf2 : 0xeb);
        }
        set(m_at.wNamingScreenCurNameLength, (int)name.size());
        set(m_at.wNamingScreenLetterCase, kind);
        set(cursor + 0x0c, column);
        set(cursor + 0x0d, row);
        co_await Frames{2};
        poll_repeating();
        const int target = row < 4 ? 0 : column < 3 ? 1 : column < 6 ? 2 : 3;
        if (pressed(A) && target == 0){
            const std::vector<uint8_t> letters_here = m_data->encode(rows[kind][(size_t)row]);
            if ((int)name.size() < most){
                name.push_back(letters_here[(size_t)column * 2]);
                if ((int)name.size() == most){
                    row = 4;
                    column = 8;
                }
            }
        }else if (pressed(A) && target == 3){
            ended = true;
        }else if (pressed(B) || (pressed(A) && target == 2)){
            if (!name.empty()){
                name.pop_back();
            }
        }else if (pressed(START)){
            row = 4;
            column = 8;
        }else if (pressed(SELECT) || (pressed(A) && target == 1)){
            kind = 1 - kind;
        }else if (pressed(PAD_UP)){
            row = row == 0 ? 4 : row - 1;
        }else if (pressed(PAD_DOWN)){
            row = row == 4 ? 0 : row + 1;
        }else if (pressed(PAD_LEFT)){
            column = target == 0 ? (column == 0 ? 8 : column - 1) : (target == 1 ? 6 : (target - 2) * 3);
        }else if (pressed(PAD_RIGHT)){
            column = target == 0 ? (column == 8 ? 0 : column + 1) : target == 3 ? 0 : target * 3;
        }
    }
    set(m_at.hInMenu, 0);
    m_cells = below;
    m_dirty = true;
    while (!name.empty() && name.back() == 0x7f){
        name.pop_back();
    }
    co_return m_data->decode(name.data(), name.size());
}


}
}
