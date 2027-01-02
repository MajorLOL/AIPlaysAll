/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: the screens before a new game begins
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <cstdio>
#include <functional>
#include <map>
#include <numeric>
#include <set>
#include <utility>
#include "UsumStory_FirstScreens.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumStory{


namespace{

using Say = UsumRng::Console::Say;


//  ---- Version 1.2

//  The manager of what is on the screens: eight places for views.
constexpr uint32_t VIEWS = 0x6a599c;
constexpr size_t MOST_VIEWS = 8;
//  The language that the game writes its texts in, 0 to 9 (TEXT_LANGUAGES).
constexpr uint32_t LANGUAGE_NOW = 0x671a10;
//  In the save, from the place of the trainer ID on.
constexpr uint32_t TRAINER_GIRL = 0x05;
constexpr uint32_t TRAINER_LANGUAGE = 0x35;
constexpr uint32_t TRAINER_NAME = 0x38;
constexpr uint32_t TRAINER_LOOKS = 0x54;
//  Classes: what is drawn on the upper screen, and what runs the screen.
constexpr uint32_t LANGUAGE_UPPER = 0x6700;
constexpr uint32_t LANGUAGE_FRAME = 0x6624;
//  In the object of the upper screen, as seen on a real 2DS (Ultra Sun 1.2): the list from the
//  top, 8 bytes each with the number of "Language" in front, and the place of the cursor in it.
constexpr uint32_t LANGUAGE_LIST = 0xb8;
constexpr uint32_t LANGUAGE_EACH = 8;
constexpr uint32_t LANGUAGE_CURSOR = 0x130;
constexpr uint32_t PHOTO_UPPER = 0x43ec;
constexpr uint32_t PHOTO_FRAME = 0x434c;
//  Also as seen on that 2DS: the photo that the cursor is on, 0 to 7 (RIGHT is 1 more and DOWN
//  4). While the list does not take the D-pad (a question is up, or the keyboard) it is
//  another number: none.
constexpr uint32_t PHOTO_CURSOR = 0xbc;
constexpr int PHOTO_ROWS = 2;
constexpr int PHOTO_COLUMNS = 4;
constexpr uint32_t KEYBOARD_FRAME = 0xbfe4;
constexpr uint32_t KEYBOARD_TEXT = 0xbfc0;
//  The keyboard has its text here.
constexpr uint32_t FRAME_TEXT = 0x1c;
constexpr uint32_t TEXT_LETTERS = 0x30;
constexpr uint32_t TEXT_PAGE = 0x54;
constexpr uint32_t TEXT_SHIFT = 0x5c;
constexpr uint32_t TEXT_LENGTH = 0x60;
constexpr uint32_t TEXT_LIMIT = 0x64;
constexpr uint32_t TEXT_OPEN = 0x90;

constexpr uint32_t FIRST_MODULE = 0x6df000;
constexpr uint32_t CODE_START = 0x100000;
constexpr uint32_t HEAP_START = 0x30000000;
constexpr uint32_t HEAP_END = 0x34184000;

//  The list of the language screen from the top: as in the text file of the game for that
//  screen (the same in English and in Spanish) and as Bulbapedia names them.
constexpr std::array<Language, 9> LIST = {
    Language::ENGLISH, Language::SPANISH, Language::FRENCH, Language::GERMAN, Language::ITALIAN, Language::JAPANESE, Language::KOREAN,
    Language::CHINESE_SIMPLIFIED, Language::CHINESE_TRADITIONAL,
};
//  By the number at LANGUAGE_NOW. (Japanese is there twice: with and without kanji.)
constexpr std::array<Language, 10> TEXT_LANGUAGES = {
    Language::JAPANESE, Language::JAPANESE, Language::ENGLISH, Language::FRENCH, Language::ITALIAN, Language::GERMAN, Language::SPANISH,
    Language::KOREAN, Language::CHINESE_SIMPLIFIED, Language::CHINESE_TRADITIONAL,
};

//  A button: so long it is held, and so long the screen has to react.
constexpr int HOLD_MS = 100;
//  The D-pad is held shorter. On a real 2DS the list of languages goes on for as long as it is
//  held: 100 ms were 2 places there, and 140 ms were 3. What does not work is tried otherwise.
constexpr std::array<int, 4> PAD_MS = {50, 100, 35, 70};
constexpr int SHORTEST_PAD_MS = 20;
constexpr int LONGEST_PAD_MS = 140;
constexpr double SETTLE_MS = 380;
constexpr double REACT_MS = 900;
//  Between two A's of a question.
constexpr double NEXT_A_MS = 1600;
//  For the photo: every A too many is a letter in the name, and it has room for 12.
constexpr int MOST_A_PHOTO = 8;
//  After No to a question: the keyboard comes back after 2.1 to 2.5 seconds.
constexpr double BACK_MS = 2800;
//  So long a screen is tried before the player has to do it. (One more try begins before that.)
constexpr double LONGEST_TRY_MS = 120000;
//  One look at the memory takes at most so long: over Wi-Fi each piece takes about 0.1 second.
constexpr double LONGEST_LOOK_MS = 3000;


uint32_t u32_at(const std::vector<uint8_t>& bytes, size_t at){
    return at + 4 > bytes.size() ? 0 :
        (uint32_t)bytes[at] | ((uint32_t)bytes[at + 1] << 8) | ((uint32_t)bytes[at + 2] << 16) | ((uint32_t)bytes[at + 3] << 24);
}
bool in_heap(uint32_t address){
    return address >= HEAP_START && address < HEAP_END && address % 4 == 0;
}
uint32_t word(World& world, uint32_t address){
    const auto bytes = world.bytes(address, 4);
    return bytes ? u32_at(*bytes, 0) : 0;
}
std::string hex(uint32_t value){
    char text[16];
    snprintf(text, sizeof(text), "%x", (unsigned)value);
    return text;
}
std::string with(const std::vector<std::string>& all, const char* between = ", "){
    std::string ret;
    for (const std::string& one : all){
        ret += (ret.empty() ? "" : between) + one;
    }
    return ret;
}

int place_in_list(Language language){
    return (int)(std::find(LIST.begin(), LIST.end(), language) - LIST.begin());
}


//  The parts of the game that are loaded, and where.
struct Part{
    uint32_t address = 0;
    std::string name;
};
std::vector<Part> parts_of(World& world){
    std::vector<Part> ret;
    uint32_t address = FIRST_MODULE;
    for (size_t c = 0; c < 60 && address >= FIRST_MODULE && address < HEAP_START && address % 0x1000 == 0; c++){
        const auto header = world.bytes(address + 0x80, 12);
        if (!header || u32_at(*header, 0) != 0x44584946){
            break;
        }
        Part part{address, ""};
        for (const uint8_t letter : world.bytes(u32_at(*header, 4), 24).value_or(std::vector<uint8_t>())){
            if (letter < 0x21 || letter > 0x7e){
                break;
            }
            part.name += (char)letter;
        }
        ret.push_back(std::move(part));
        address = u32_at(*header, 8);
        if (std::any_of(ret.begin(), ret.end(), [&](const Part& other){ return other.address == address; })){
            break;
        }
    }
    return ret;
}
uint32_t address_of(const std::vector<Part>& parts, const std::string& name){
    for (const Part& part : parts){
        if (part.name == name){
            return part.address;
        }
    }
    return 0;
}

//  The 3DS itself looks for an object by its class: that can take seconds. "good": of more
//  than one (the memory of an old one can still be there) the first that is right.
constexpr uint32_t PIECE = 0x400000;
std::optional<uint32_t> search_for(
    UsumRng::Console& console, uint32_t vtable, const std::function<bool(uint32_t)>& good = nullptr, uint32_t start = HEAP_START, uint32_t end = HEAP_END
){
    const std::vector<uint8_t> what{(uint8_t)vtable, (uint8_t)(vtable >> 8), (uint8_t)(vtable >> 16), (uint8_t)(vtable >> 24)};
    for (uint32_t at = start; at < end; at += PIECE){
        uint32_t from = at;
        const uint32_t until = std::min(at + PIECE, end);
        uint32_t found = 0;
        while (from < until && console.search(from, until - from, what, found)){
            if (found % 4 == 0 && (!good || good(found))){
                return found;
            }
            from = found + 1;
        }
    }
    return std::nullopt;
}


//  ---- Finds the cursor of a screen, and moves it

//  Where the cursor is in the memory is not known. So the D-pad is pressed there and back,
//  and the number that goes along with it (1, 2, 3, 2, ...) is the cursor.
class Cursor{
public:
    Cursor(UsumRng::Console& console, World& world, std::string screen, std::vector<uint32_t> classes)
        : m_console(console)
        , m_world(world)
        , m_screen(std::move(screen))
        , m_classes(std::move(classes))
    {}

    //  False: no object of this screen can be found. "wide": looks at more that they point
    //  to, which takes longer. "search": when nothing on the screens leads to them the 3DS
    //  looks for them itself.
    bool find_objects(bool wide, bool search);
    //  Waits for them, for when the screen is still coming.
    bool wait_for_objects();
    //  At how much of it learn() and press_and_see() look: only the objects of this screen
    //  (fast), or also what is around them.
    void look_at_own(bool own);
    //  At all of it, and what changes by itself there.
    void look_around(){ look_at_own(false); idle(); }
    //  A wide look does not take too long here.
    bool is_fast() const{ return m_piece_ms * 200 < LONGEST_LOOK_MS; }
    //  The object of this class: where it is. 0: not found.
    uint32_t object(uint32_t of_class) const;
    //  The cursor is known: this number in the object of that class, from 0, to the right and
    //  then the next row. True: it was seen to go along with the D-pad.
    bool take_known(uint32_t of_class, size_t at, int rows, int columns);

    //  Presses the D-pad there and back, and looks for the number. "list": it goes down, and
    //  only when the numbers say so also to the sides. False: there is none.
    bool learn(bool list);
    //  Nothing at all changed in the last learn().
    bool saw_nothing() const{ return m_saw_nothing; }
    //  How many places there are, and the cursor ends up at the first.
    bool measure();
    //  There should be so many: is that so when the presses were worth more than one place?
    //  (Right, and then at once at the end of the row: that looks like two places.)
    bool could_be(int places);

    int rows() const{ return m_rows; }
    int columns() const{ return m_columns; }
    //  From the left to the right, and then the next row. -1: cannot be read.
    int now();
    bool go_to(int place);

    //  For a cursor that cannot be read. One press; true: something in the objects changed
    //  that does not change by itself.
    bool press_and_see(const char* button);
    //  Presses it until nothing changes any more: how often something did. -1: it does not
    //  end.
    int press_to_the_end(const char* button);
    //  All numbers, for an eye on what else follows the cursor.
    using Picture = std::vector<std::vector<uint8_t>>;
    Picture take();
    size_t bytes_of(size_t piece) const{ return m_pieces[piece].size; }
    size_t pieces() const{ return m_pieces.size(); }
    std::string name_of(size_t piece, size_t at) const{ return m_pieces[piece].name + " +" + hex((uint32_t)at); }

    void log_numbers(const std::string& when);
    std::string where() const;

private:
    struct Piece{
        uint32_t address = 0;
        size_t size = 0;
        std::string name;
        bool own = false;       //  Its class is of this screen.
        bool close_by = false;      //  One of the classes that were asked for points to it.
    };
    struct Spot{
        size_t piece = 0;
        size_t at = 0;
        size_t width = 0;       //  0: none
    };
    struct Axis{
        Spot spot;
        //  How much one press changes the number.
        int step = 0;
        int first = 0;
        int size = 1;
        const char* on = "";
        const char* back = "";
        bool there() const{ return spot.width != 0; }
    };
    struct Found{
        Spot spot;
        int step = 0;
    };

    static std::optional<int> number(const std::vector<uint8_t>& bytes, size_t at, size_t width);
    std::optional<int> read(const Spot& spot);
    void idle();
    std::vector<Found> probe(const char* on, const char* back);
    //  The numbers that go one of these ways in the pictures.
    std::vector<Found> follow(const std::vector<Picture>& pictures, const std::vector<std::vector<int>>& ways) const;
    //  Those of this screen that go the right way, now by one place and then by more.
    std::vector<Found> follow_loosely(const std::vector<Picture>& pictures, const std::vector<int>& moves) const;
    //  Presses it, and waits until the number changes. std::nullopt: it cannot be read.
    std::optional<int> move(const Axis& axis, const char* button);
    bool measure(Axis& axis);
    //  One press there and one back, to see whether the number goes along.
    bool goes_along(const Axis& axis);
    //  It does not change by itself, also not at another moment.
    bool is_still(const Found& found);
    void press(const char* button){ m_console.press({{button}}, m_pad_ms); }

private:
    UsumRng::Console& m_console;
    World& m_world;
    const std::string m_screen;
    const std::vector<uint32_t> m_classes;
    std::vector<Piece> m_pieces;
    //  So many of them are looked at, and so long one takes.
    size_t m_looked_at = 0;
    double m_piece_ms = 0;
    //  What changes by itself.
    Picture m_restless;
    //  How often learn() was tried, and how long the D-pad is held now.
    size_t m_learned = 0;
    int m_pad_ms = PAD_MS[0];
    bool m_slow = false;
    bool m_saw_nothing = false;
    Axis m_down;
    Axis m_across;
    //  One number for both directions.
    bool m_one = false;
    int m_rows = 0;
    int m_columns = 0;
};


//  The ways in which a cursor can go through a row: how long that is, where it starts, and
//  whether it stays at the end or goes on at the other end. The places after each press
//  (1 on, -1 back).
std::vector<std::vector<int>> ways_through(const std::vector<int>& moves){
    std::vector<std::vector<int>> ret;
    for (int size = 2; size <= 12; size++){
        for (int start = 0; start < size; start++){
            for (const bool around : {false, true}){
                std::vector<int> places{start};
                for (const int one : moves){
                    const int next = places.back() + one;
                    places.emplace_back(around ? (next + size) % size : std::clamp(next, 0, size - 1));
                }
                ret.push_back(std::move(places));
            }
        }
    }
    return ret;
}
//  How much a press changes this number, when it is the place in a row. 0: it is not that.
int step_of(const std::vector<int>& values, const std::vector<std::vector<int>>& ways){
    for (const std::vector<int>& places : ways){
        int step = 0;
        bool fits = true;
        for (size_t c = 1; c < values.size() && fits; c++){
            const int went = places[c] - places[c - 1];
            const int changed = values[c] - values[c - 1];
            if (went == 0 || changed % went != 0 || changed / went <= 0){
                fits = went == 0 && changed == 0;
            }else if (step == 0){
                step = changed / went;
            }else{
                fits = step == changed / went;
            }
        }
        if (fits && step > 0 && step <= 9 && values[0] - step * places[0] >= 0){
            return step;
        }
    }
    return 0;
}
//  "0 0 0 0 0 p" as "0*5 p".
std::string shorter(const std::string& numbers){
    std::string ret;
    std::string last;
    size_t times = 0;
    const auto add = [&]{
        if (times != 0){
            ret += (ret.empty() ? "" : " ") + last + (times == 1 ? "" : "*" + std::to_string(times));
        }
    };
    for (size_t c = 0; c < numbers.size();){
        const size_t end = std::min(numbers.find(' ', c), numbers.size());
        const std::string one = numbers.substr(c, end - c);
        if (one != last){
            add();
            last = one;
            times = 0;
        }
        times++;
        c = end + 1;
    }
    add();
    return ret;
}


bool Cursor::find_objects(bool wide, bool search){
    const double began = m_console.now();
    m_pieces.clear();
    m_restless.clear();
    const std::vector<Part> parts = parts_of(m_world);
    const auto name_of_class = [&](uint32_t vtable) -> std::string{
        const Part* of = nullptr;
        for (const Part& part : parts){
            if (part.address <= vtable && vtable < part.address + 0x200000 && (of == nullptr || part.address > of->address)){
                of = &part;
            }
        }
        return
            of != nullptr ? of->name + ":" + hex(vtable - of->address) :
            vtable >= CODE_START && vtable < FIRST_MODULE && vtable % 4 == 0 ? "main:" + hex(vtable) : "";
    };
    const std::string own = m_screen + ":";

    std::vector<uint32_t> now;
    const uint32_t views = word(m_world, VIEWS);
    const auto list = in_heap(views) ? m_world.bytes(views, 4 * MOST_VIEWS) : std::nullopt;
    for (size_t c = 0; list && c < MOST_VIEWS; c++){
        now.emplace_back(u32_at(*list, 4 * c));
    }
    bool found = false;
    std::set<uint32_t> close_by;
    const auto look_through = [&](size_t most){
        std::set<uint32_t> seen;
        for (const Piece& piece : m_pieces){
            seen.insert(piece.address);
        }
        for (int step = 0; step < 3; step++){
            std::vector<uint32_t> next;
            std::vector<uint32_t> later;
            for (const uint32_t address : now){
                if (!in_heap(address) || m_pieces.size() >= most || !seen.insert(address).second){
                    continue;
                }
                const size_t size = std::min<size_t>(0x180, HEAP_END - address);
                const auto bytes = m_world.bytes(address, size);
                if (!bytes){
                    continue;
                }
                const std::string name = name_of_class(u32_at(*bytes, 0));
                const bool is_own = name.compare(0, own.size(), own) == 0;
                const bool is_asked = is_own && std::any_of(m_classes.begin(), m_classes.end(), [&](uint32_t one){ return name == own + hex(one); });
                found |= is_own;
                m_pieces.push_back({address, size, name.empty() ? "step " + std::to_string(step) + " of the views" : name, is_own});
                //  (Of the others not everything that they point to: that would be half of the game.)
                if (is_own || step == 0 || wide){
                    for (size_t c = 4; c + 4 <= size; c += 4){
                        (is_own ? next : later).emplace_back(u32_at(*bytes, c));
                        if (is_asked){
                            close_by.insert(u32_at(*bytes, c));
                        }
                    }
                }
            }
            next.insert(next.end(), later.begin(), later.end());
            now = std::move(next);
        }
    };
    const size_t most = wide ? 200 : 60;
    look_through(most);
    if (!found && search){
        if (const uint32_t base = address_of(parts, m_screen)){
            now.clear();
            for (const uint32_t one : m_classes){
                if (const auto address = search_for(m_console, base + one)){
                    now.emplace_back(*address);
                }
            }
            look_through(most + 30);
        }
    }
    //  Its own objects are believed first, and then what they point to.
    for (Piece& piece : m_pieces){
        piece.close_by = close_by.contains(piece.address);
    }
    std::stable_partition(m_pieces.begin(), m_pieces.end(), [](const Piece& piece){ return piece.own || piece.close_by; });
    std::stable_partition(m_pieces.begin(), m_pieces.end(), [](const Piece& piece){ return piece.own; });
    m_piece_ms = m_pieces.empty() ? 0 : (m_console.now() - began) / (double)m_pieces.size();
    look_at_own(false);
    std::vector<std::string> names;
    for (const Piece& piece : m_pieces){
        if (piece.own){
            names.emplace_back(piece.name + " at " + hex(piece.address));
        }
    }
    if (!found && !search){
        return false;
    }
    m_console.log(
        "Objects of " + m_screen + ": " + (names.empty() ? std::string("none found") : with(names)) + ". Looking at " + std::to_string(m_pieces.size()) +
        " pieces of memory.", Say::PLAIN
    );
    return found;
}

void Cursor::look_at_own(bool own){
    const size_t owns = (size_t)std::count_if(m_pieces.begin(), m_pieces.end(), [](const Piece& piece){ return piece.own; });
    const size_t most = m_piece_ms <= 0 ? m_pieces.size() : (size_t)(LONGEST_LOOK_MS / m_piece_ms);
    m_looked_at = own && owns != 0 ? owns : std::min(std::max(most, owns + 10), m_pieces.size());
}
uint32_t Cursor::object(uint32_t of_class) const{
    const std::string name = m_screen + ":" + hex(of_class);
    for (const Piece& piece : m_pieces){
        if (piece.own && piece.name == name){
            return piece.address;
        }
    }
    return 0;
}

bool Cursor::wait_for_objects(){
    for (int c = 0; c < 9; c++){
        m_console.wait(700);
        if (find_objects(false, c == 3 || c == 8)){
            //  (So that it takes the D-pad.)
            m_console.wait(700);
            return true;
        }
        if (!m_world.has_module(m_screen)){
            break;
        }
    }
    return false;
}

Cursor::Picture Cursor::take(){
    Picture ret(m_pieces.size());
    for (size_t c = 0; c < m_looked_at; c++){
        if (auto bytes = m_world.bytes(m_pieces[c].address, m_pieces[c].size)){
            ret[c] = std::move(*bytes);
        }
    }
    return ret;
}
void Cursor::idle(){
    if (m_restless.size() != m_pieces.size()){
        m_restless.clear();
        for (const Piece& piece : m_pieces){
            m_restless.emplace_back(piece.size, (uint8_t)0);
        }
    }
    Picture before = take();
    for (const double ms : {70.0, 130.0, 210.0}){
        m_console.wait(ms);
        Picture now = take();
        for (size_t piece = 0; piece < now.size(); piece++){
            for (size_t c = 0; piece < m_looked_at && c < m_restless[piece].size(); c++){
                if (now[piece].size() != before[piece].size() || (c < now[piece].size() && now[piece][c] != before[piece][c])){
                    m_restless[piece][c] = 1;
                }
            }
        }
        before = std::move(now);
    }
}
std::optional<int> Cursor::number(const std::vector<uint8_t>& bytes, size_t at, size_t width){
    if (at + width > bytes.size()){
        return std::nullopt;
    }
    const uint32_t value = width == 4 ? u32_at(bytes, at) : bytes[at];
    return value > 60 ? std::nullopt : std::optional<int>((int)value);
}
std::optional<int> Cursor::read(const Spot& spot){
    const auto bytes = m_world.bytes(m_pieces[spot.piece].address + (uint32_t)spot.at, spot.width);
    return bytes ? number(*bytes, 0, spot.width) : std::nullopt;
}

bool Cursor::press_and_see(const char* button){
    const Picture before = take();
    press(button);
    m_console.wait(m_slow ? 2 * SETTLE_MS : SETTLE_MS);
    const Picture after = take();
    for (size_t piece = 0; piece < after.size(); piece++){
        for (size_t c = 0; c < after[piece].size() && c < before[piece].size() && piece < m_restless.size(); c++){
            if (m_restless[piece][c] == 0 && after[piece][c] != before[piece][c]){
                return true;
            }
        }
    }
    return false;
}

int Cursor::press_to_the_end(const char* button){
    int ret = 0;
    for (int nothing = 0; nothing < 3;){
        if (press_and_see(button)){
            nothing = 0;
            if (++ret > 12){
                return -1;
            }
        }else{
            nothing++;
        }
    }
    return ret;
}

std::vector<Cursor::Found> Cursor::follow(const std::vector<Picture>& pictures, const std::vector<std::vector<int>>& ways) const{
    std::vector<Found> ret;
    std::vector<int> values;
    for (const size_t width : {(size_t)4, (size_t)1}){
        for (size_t piece = 0; piece < m_pieces.size(); piece++){
            for (size_t at = 0; at + width <= m_pieces[piece].size; at += width){
                const auto restless = m_restless[piece].begin() + (ptrdiff_t)at;
                if (std::any_of(restless, restless + (ptrdiff_t)width, [](uint8_t one){ return one != 0; })){
                    continue;
                }
                values.clear();
                for (const Picture& picture : pictures){
                    if (const auto value = number(picture[piece], at, width)){
                        values.emplace_back(*value);
                    }
                }
                if (values.size() != pictures.size() || std::count(values.begin(), values.end(), values[0]) == (ptrdiff_t)values.size()){
                    continue;
                }
                if (const int step = step_of(values, ways)){
                    //  (A word that was found already is not a byte once more.)
                    if (width == 4 || std::none_of(ret.begin(), ret.end(), [&](const Found& other){
                        return other.spot.width == 4 && other.spot.piece == piece && other.spot.at == at / 4 * 4;
                    })){
                        ret.push_back({{piece, at, width}, step});
                    }
                }
            }
        }
    }
    return ret;
}

std::vector<Cursor::Found> Cursor::follow_loosely(const std::vector<Picture>& pictures, const std::vector<int>& moves) const{
    std::vector<Found> ret;
    for (const size_t width : {(size_t)4, (size_t)1}){
        for (size_t piece = 0; piece < m_looked_at; piece++){
            const bool near_it = m_pieces[piece].own || m_pieces[piece].close_by;
            for (size_t at = 0; near_it && at + width <= m_pieces[piece].size; at += width){
                const auto restless = m_restless[piece].begin() + (ptrdiff_t)at;
                if (std::any_of(restless, restless + (ptrdiff_t)width, [](uint8_t one){ return one != 0; })){
                    continue;
                }
                std::optional<int> last = number(pictures[0][piece], at, width);
                int step = 0;
                int there = 0;
                int back = 0;
                for (size_t c = 0; c < moves.size() && last; c++){
                    const std::optional<int> now = number(pictures[c + 1][piece], at, width);
                    const int went = now ? (*now - *last) * moves[c] : -1;
                    last = went < 0 || went > 9 ? std::nullopt : now;
                    step = std::gcd(step, went);
                    (moves[c] > 0 ? there : back) += went > 0;
                }
                if (last && there != 0 && back != 0 && there + back >= 3){
                    ret.push_back({{piece, at, width}, step});
                }
            }
        }
    }
    return ret;
}

std::vector<Cursor::Found> Cursor::probe(const char* on, const char* back){
    const std::vector<int> moves{1, 1, -1, -1, 1, -1};
    const std::vector<std::vector<int>> ways = ways_through(moves);
    std::vector<Picture> pictures{take()};
    for (const int one : moves){
        press(one > 0 ? on : back);
        m_console.wait(m_slow ? 2 * SETTLE_MS : SETTLE_MS);
        pictures.emplace_back(take());
    }
    //  Which presses did something? (At the end of a list one does nothing.)
    std::vector<bool> did;
    for (size_t c = 1; c < pictures.size(); c++){
        bool changed = false;
        for (size_t piece = 0; piece < m_pieces.size() && !changed; piece++){
            for (size_t i = 0; i < m_pieces[piece].size && !changed; i++){
                changed =
                    i < pictures[c][piece].size() && i < pictures[c - 1][piece].size() && m_restless[piece][i] == 0 &&
                    pictures[c][piece][i] != pictures[c - 1][piece][i];
            }
        }
        did.emplace_back(changed);
    }
    const ptrdiff_t nothing = std::count(did.begin(), did.end(), false);
    m_saw_nothing &= nothing == (ptrdiff_t)did.size();
    std::vector<Found> ret = follow(pictures, ways);
    if (ret.empty() && nothing != (ptrdiff_t)did.size()){
        //  Did one of the presses get lost?
        std::vector<std::vector<int>> more;
        for (size_t c = 0; c < moves.size(); c++){
            std::vector<int> others = moves;
            others[c] = 0;
            const std::vector<std::vector<int>> some = ways_through(others);
            more.insert(more.end(), some.begin(), some.end());
        }
        ret = follow(pictures, more);
    }
    if (ret.empty() && nothing != (ptrdiff_t)did.size()){
        ret = follow_loosely(pictures, moves);
    }
    std::vector<std::string> names;
    for (size_t c = 0; c < std::min<size_t>(ret.size(), 8); c++){
        names.emplace_back(name_of(ret[c].spot.piece, ret[c].spot.at) + (ret[c].spot.width == 1 ? " (a byte)" : "") + " by " + std::to_string(ret[c].step));
    }
    m_console.log(
        std::string(on) + " and " + back + ": " + std::to_string(ret.size()) + " numbers go along" + (names.empty() ? "" : ": " + with(names)) +
        (ret.size() > names.size() ? ", ..." : "") + "." + (nothing == 0 ? "" : " After " + std::to_string(nothing) + " of 6 presses nothing changed.") +
        " (Held for " + std::to_string(m_pad_ms) + " ms.)",
        Say::PLAIN
    );
    return ret;
}

bool Cursor::is_still(const Found& found){
    const std::optional<int> first = read(found.spot);
    for (const double ms : {20.0, 45.0, 75.0, 110.0, 160.0, 15.0}){
        m_console.wait(ms);
        if (!first || read(found.spot) != first){
            return false;
        }
    }
    return true;
}

bool Cursor::learn(bool list){
    m_down = Axis();
    m_across = Axis();
    m_one = false;
    m_pad_ms = PAD_MS[m_learned++ % PAD_MS.size()];
    m_slow = m_learned > 1;
    m_saw_nothing = true;
    idle();
    //  (Of many numbers only the first ones are looked at: its own.)
    const auto still = [&](std::vector<Found> all){
        std::vector<Found> ret;
        for (size_t c = 0; c < all.size() && c < 30 && ret.size() < 6; c++){
            if (is_still(all[c])){
                ret.emplace_back(all[c]);
            }
        }
        return ret;
    };
    const std::vector<Found> down = still(probe("DOWN", "UP"));
    //  (Where a press down is worth more than one place there are columns.)
    std::vector<Found> sides;
    if (!list || down.empty() || std::any_of(down.begin(), down.end(), [](const Found& one){ return one.step > 1; })){
        sides = still(probe("RIGHT", "LEFT"));
    }
    const auto take_one = [](Axis& axis, const Found& found, const char* on, const char* back){
        axis.spot = found.spot;
        axis.step = found.step;
        axis.on = on;
        axis.back = back;
    };
    //  One number that both directions change says everything.
    for (const Found& a : down){
        for (const Found& b : sides){
            if (
                !m_one && (!list || a.step > b.step) && a.spot.piece == b.spot.piece && a.spot.at == b.spot.at && a.spot.width == b.spot.width && a.step != b.step &&
                std::max(a.step, b.step) % std::min(a.step, b.step) == 0
            ){
                take_one(m_down, a, "DOWN", "UP");
                take_one(m_across, b, "RIGHT", "LEFT");
                m_one = true;
            }
        }
    }
    if (!m_one){
        const auto best = [](const std::vector<Found>& all){
            return std::min_element(all.begin(), all.end(), [](const Found& a, const Found& b){ return a.step < b.step; });
        };
        if (!down.empty()){
            take_one(m_down, *best(down), "DOWN", "UP");
        }
        if (!sides.empty()){
            take_one(m_across, *best(sides), "RIGHT", "LEFT");
        }
    }
    return m_down.there() || m_across.there();
}

std::optional<int> Cursor::move(const Axis& axis, const char* button){
    const std::optional<int> before = read(axis.spot);
    if (!before){
        return std::nullopt;
    }
    press(button);
    const double until = m_console.now() + REACT_MS;
    std::optional<int> now = before;
    while (now == before && m_console.now() < until){
        m_console.wait(40);
        now = read(axis.spot);
    }
    //  (The next press has to be a new one.)
    m_console.wait(180);
    now = read(axis.spot);
    //  Too far: shorter. Nothing at all: it may not have arrived.
    const int went = now ? std::abs(*now - *before) : 0;
    if (went > axis.step){
        m_pad_ms = std::max(m_pad_ms * 2 / 3, SHORTEST_PAD_MS);
    }else if (went == 0){
        m_pad_ms = std::min(m_pad_ms + 10, LONGEST_PAD_MS);
    }
    return now;
}

bool Cursor::goes_along(const Axis& axis){
    std::optional<int> last = read(axis.spot);
    //  Away from where it is, and back.
    bool away = last && *last / axis.step % axis.size < axis.size - 1;
    for (int turns = 0, lost = 0; last && *last < m_rows * m_columns && lost < 4;){
        const std::optional<int> next = move(axis, away ? axis.on : axis.back);
        const int went = next ? (*next - *last) * (away ? 1 : -1) : -1;
        if (went < 0 || went % axis.step != 0){
            return false;
        }
        turns += went > 0;
        away ^= went > 0;
        lost = went > 0 ? 0 : lost + 1;
        last = next;
        if (turns == 2){
            return true;
        }
    }
    return false;
}
bool Cursor::take_known(uint32_t of_class, size_t at, int rows, int columns){
    for (size_t c = 0; c < m_pieces.size(); c++){
        if (!m_pieces[c].own || m_pieces[c].address != object(of_class)){
            continue;
        }
        m_down = Axis{{c, at, 4}, columns, 0, rows, "DOWN", "UP"};
        m_across = columns > 1 ? Axis{{c, at, 4}, 1, 0, columns, "RIGHT", "LEFT"} : Axis();
        m_one = columns > 1;
        m_rows = rows;
        m_columns = columns;
        m_pad_ms = PAD_MS[0];
        return goes_along(m_down) && (columns == 1 || goes_along(m_across));
    }
    return false;
}

bool Cursor::measure(Axis& axis){
    std::optional<int> now = read(axis.spot);
    std::optional<int> first;
    std::optional<int> last;
    int stays = 0;
    for (int c = 0; c < 30 && now && !first; c++){
        const std::optional<int> next = move(axis, axis.back);
        if (!next){
            return false;
        }
        if (*next == *now){
            //  (One press can get lost, three do not.)
            if (++stays == 3){
                first = now;
            }
        }else if (*next > *now){
            //  Around to the other end. Which place is the first one is only sure when every
            //  place was seen: a press can be worth more than one.
            std::set<int> all{*now, *next};
            for (int i = 0; i < 16; i++){
                const std::optional<int> other = move(axis, axis.back);
                if (!other){
                    return false;
                }
                all.insert(*other);
            }
            first = *all.begin();
            last = *all.rbegin();
            int step = 0;
            for (const int one : all){
                step = std::gcd(step, one - *first);
            }
            if (step == 0 || (size_t)((*last - *first) / step + 1) != all.size()){
                return false;
            }
            axis.step = step;
        }else{
            //  (One press can be worth more than one place.)
            axis.step = std::gcd(axis.step, *now - *next);
            stays = 0;
        }
        now = next;
    }
    if (!first){
        return false;
    }
    now = read(axis.spot);
    stays = 0;
    for (int c = 0; c < 30 && !last && now; c++){
        const std::optional<int> next = move(axis, axis.on);
        if (!next){
            return false;
        }
        if (*next == *now){
            if (++stays == 3){
                last = now;
            }
        }else if (*next < *now){
            return false;
        }else{
            axis.step = std::gcd(axis.step, *next - *now);
            stays = 0;
        }
        now = next;
    }
    if (!last || (*last - *first) % axis.step != 0){
        return false;
    }
    axis.first = *first;
    axis.size = (*last - *first) / axis.step + 1;
    //  Back to the first.
    for (int c = 0; c < 30; c++){
        now = read(axis.spot);
        if (!now || *now == *first){
            break;
        }
        (void)move(axis, axis.back);
    }
    return now && *now == *first;
}
bool Cursor::measure(){
    if (m_down.there() && !measure(m_down)){
        return false;
    }
    if (m_across.there() && !measure(m_across)){
        return false;
    }
    if (m_one){
        const int more = std::max(m_down.step, m_across.step);
        const int less = std::min(m_down.step, m_across.step);
        const bool by_rows = m_down.step > m_across.step;
        m_columns = by_rows ? more / less : m_across.size;
        m_rows = by_rows ? m_down.size : more / less;
        m_down.first = m_across.first = std::min(m_down.first, m_across.first);
    }else{
        m_rows = m_down.size;
        m_columns = m_across.size;
    }
    m_console.log(
        "The cursor: " + where() + ". " + std::to_string(m_rows) + (m_rows == 1 ? " row" : " rows") + " with " + std::to_string(m_columns) +
        (m_columns == 1 ? " place" : " places") + ".", Say::PLAIN
    );
    return true;
}
bool Cursor::could_be(int places){
    if (m_rows * m_columns == places){
        return true;
    }
    const auto with_ones = [](const Axis& axis){ return axis.there() ? (axis.size - 1) * axis.step + 1 : 1; };
    const int rows = with_ones(m_down);
    const int columns = with_ones(m_across);
    const bool same =
        m_down.there() && m_across.there() && m_down.spot.piece == m_across.spot.piece && m_down.spot.at == m_across.spot.at && m_down.spot.width == m_across.spot.width;
    if (same){
        //  One number that goes on in the next row.
        if (m_down.step != columns || m_down.size * columns != places){
            return false;
        }
        m_one = true;
        m_rows = m_down.size;
        m_down.first = m_across.first = std::min(m_down.first, m_across.first);
    }else{
        if (rows * columns != places){
            return false;
        }
        m_down.step = m_down.there() ? 1 : 0;
        m_down.size = rows;
        m_rows = rows;
    }
    m_across.step = m_across.there() ? 1 : 0;
    m_across.size = columns;
    m_columns = columns;
    m_console.log("With one place for each: " + std::to_string(m_rows) + " and " + std::to_string(m_columns) + ".", Say::PLAIN);
    return true;
}
std::string Cursor::where() const{
    std::string ret;
    for (const Axis* axis : {&m_down, &m_across}){
        if (axis->there()){
            ret += (ret.empty() ? "" : ", ") + std::string(axis->on) + " " + name_of(axis->spot.piece, axis->spot.at) + (axis->spot.width == 1 ? " (a byte)" : "") +
                " by " + std::to_string(axis->step) + " from " + std::to_string(axis->first);
        }
    }
    return ret.empty() ? "not found" : ret;
}

int Cursor::now(){
    const std::optional<int> down = m_down.there() ? read(m_down.spot) : std::optional<int>(0);
    const std::optional<int> across = m_across.there() ? read(m_across.spot) : std::optional<int>(0);
    if (!down || !across){
        return -1;
    }
    int row = m_down.there() ? (*down - m_down.first) / m_down.step : 0;
    int column = m_across.there() ? (*across - m_across.first) / m_across.step : 0;
    if (m_one){
        const int place = (*down - m_down.first) / std::min(m_down.step, m_across.step);
        const bool by_rows = m_down.step > m_across.step;
        row = by_rows ? place / m_columns : place % m_rows;
        column = by_rows ? place % m_columns : place / m_rows;
    }
    return row < 0 || column < 0 || row >= m_rows || column >= m_columns ? -1 : row * m_columns + column;
}
bool Cursor::go_to(int place){
    int stays = 0;
    int last = -1;
    for (int c = 0; c < 40; c++){
        const int at = now();
        stays = at == last ? stays + 1 : 0;
        last = at;
        if (at < 0 || stays >= 5){
            return false;
        }
        if (at == place){
            //  (Does it stay there?)
            m_console.wait(250);
            if (now() == place){
                return true;
            }
            continue;
        }
        const int rows_to_go = place / m_columns - at / m_columns;
        const int columns_to_go = place % m_columns - at % m_columns;
        //  (The last row can be shorter: then to the side first.)
        const bool down = rows_to_go != 0 && (stays % 2 == 0 || columns_to_go == 0);
        const Axis& axis = down ? m_down : m_across;
        const bool on = (down ? rows_to_go : columns_to_go) > 0;
        if (!axis.there() || !move(axis, on ? axis.on : axis.back)){
            return false;
        }
    }
    return false;
}

void Cursor::log_numbers(const std::string& when){
    for (const Piece& piece : m_pieces){
        if (piece.own){
            m_console.log("Numbers of " + piece.name + " " + when + ": " + shorter(m_world.numbers_of(piece.address, 0x150)), Say::PLAIN);
        }
    }
}


//  ---- The keys of the keyboard, as they are in English

struct Key{
    char16_t low;
    char16_t high;
    int x;
    int y;
};
//  (2642 and 2640 are the signs for male and female; the game has numbers of its own.)
constexpr char16_t MALE = 0xe08e;
constexpr char16_t FEMALE = 0xe08f;
const std::vector<Key>& keys(){
    static const std::vector<Key> ALL = []{
        std::vector<Key> ret;
        const auto row = [&](const std::u16string& low, const std::u16string& high, int x, int y){
            for (size_t c = 0; c < low.size(); c++){
                ret.push_back({low[c], high[c], x + 20 * (int)c, y});
            }
        };
        row(u"qwertyuiop", u"QWERTYUIOP", 40, 109);
        row(u"asdfghjkl\u2019:\u00e9", u"ASDFGHJKL\u2019:\u00c9", 50, 144);
        row(u"zxcvbnm,.?\u201c\u201d", u"ZXCVBNM,.?\u201c\u201d", 60, 179);
        row(u"!1234567890", u"!\ue08e\ue08f+-*/=%()", 30, 74);
        ret.push_back({u' ', u' ', 119, 214});
        return ret;
    }();
    return ALL;
}
constexpr std::pair<int, int> KEY_DELETE = {265, 74};
constexpr std::pair<int, int> KEY_DONE = {260, 109};
constexpr std::pair<int, int> KEY_SHIFT = {255, 214};
constexpr std::pair<int, int> KEY_LETTERS = {304, 140};     //  On the other page: back to this one.
constexpr size_t MOST_LETTERS = 12;

bool is_letter(char16_t letter){
    return (letter >= u'a' && letter <= u'z') || (letter >= u'A' && letter <= u'Z');
}
char16_t other_case(char16_t letter){
    return is_letter(letter) ? (char16_t)(letter ^ 0x20) : letter;
}

//  From UTF-8, in the letters of the game. std::nullopt: "wrong" is not on the keyboard.
std::optional<std::u16string> letters_of(const std::string& name, std::string& wrong){
    std::u16string ret;
    for (size_t c = 0; c < name.size();){
        const uint8_t first = (uint8_t)name[c];
        const size_t size = first < 0x80 ? 1 : first < 0xe0 ? 2 : first < 0xf0 ? 3 : 4;
        uint32_t value = first < 0x80 ? first : first & (0x3fu >> (size - 1));
        for (size_t i = 1; i < size; i++){
            value = value << 6 | (c + i < name.size() ? (uint32_t)(uint8_t)name[c + i] & 0x3f : 0);
        }
        value = value == '\'' ? 0x2019 : value == 0x2642 ? MALE : value == 0x2640 ? FEMALE : value;
        if (value > 0xffff || std::none_of(keys().begin(), keys().end(), [&](const Key& key){ return key.low == value || key.high == value; })){
            wrong = name.substr(c, size);
            return std::nullopt;
        }
        ret += (char16_t)value;
        c += size;
    }
    return ret;
}


//  The keyboard that is open, by the object that has its text.
class Keyboard{
public:
    Keyboard(UsumRng::Console& console, World& world, uint32_t text)
        : m_console(console)
        , m_world(world)
        , m_text(text)
    {}

    struct State{
        std::u16string text;
        int page = 0;
        bool shift = false;
        int limit = 0;
        bool open = false;
    };
    //  std::nullopt: it is not there (any more), or it is not as expected.
    std::optional<State> state(){
        if (!m_world.is_class(m_text, "StrInput", KEYBOARD_TEXT)){
            return std::nullopt;
        }
        const auto bytes = m_world.bytes(m_text + TEXT_LETTERS, TEXT_OPEN + 4 - TEXT_LETTERS);
        if (!bytes){
            return std::nullopt;
        }
        State ret;
        for (size_t c = 0; c < 16; c++){
            const char16_t letter = (char16_t)((*bytes)[2 * c] | (*bytes)[2 * c + 1] << 8);
            if (letter == 0){
                break;
            }
            ret.text += letter;
        }
        ret.page = (int)u32_at(*bytes, TEXT_PAGE - TEXT_LETTERS);
        ret.shift = (*bytes)[TEXT_SHIFT - TEXT_LETTERS] != 0;
        ret.limit = (int)u32_at(*bytes, TEXT_LIMIT - TEXT_LETTERS);
        ret.open = (*bytes)[TEXT_OPEN - TEXT_LETTERS] == 1;
        const uint32_t length = u32_at(*bytes, TEXT_LENGTH - TEXT_LETTERS);
        if (ret.limit < 1 || ret.limit > 16 || length > (uint32_t)ret.limit){
            return std::nullopt;
        }
        return ret;
    }

    bool type(const std::u16string& name);
    //  The key for "done". True: the keyboard is closed.
    bool finish();

private:
    void tap(std::pair<int, int> where, int hold_ms = 130){
        UsumRng::Press press;
        press.touch_x = where.first;
        press.touch_y = where.second;
        m_console.press(press, hold_ms);
    }
    //  Taps, and waits until the text, the page or Shift is another. std::nullopt: it is closed.
    std::optional<State> tap_and_wait(std::pair<int, int> where){
        const std::optional<State> before = state();
        if (!before || !before->open){
            return std::nullopt;
        }
        tap(where);
        const double until = m_console.now() + REACT_MS;
        std::optional<State> now = before;
        while (now && now->open && now->text == before->text && now->page == before->page && now->shift == before->shift && m_console.now() < until){
            m_console.wait(40);
            now = state();
        }
        m_console.wait(160);
        now = state();
        return now && now->open ? now : std::nullopt;
    }
    //  Takes letters away until only so many are left.
    bool shorten(size_t letters);
    bool shift(bool on);
    bool type(const std::u16string& before, char16_t letter);
    //  What this key typed: 0: nothing. std::nullopt: it does not go on.
    std::optional<char16_t> try_key(const std::u16string& before, size_t key, bool with_shift);

private:
    UsumRng::Console& m_console;
    World& m_world;
    const uint32_t m_text;
    //  Which key gives what here, as far as it was seen: its number, and with Shift or not.
    std::map<char16_t, std::pair<size_t, bool>> m_known;
    bool m_something_came = false;
};

bool Keyboard::shorten(size_t letters){
    for (int c = 0; c < 40; c++){
        const std::optional<State> now = state();
        if (!now || !now->open){
            return false;
        }
        if (now->text.size() <= letters){
            return true;
        }
        const std::optional<State> after = tap_and_wait(KEY_DELETE);
        if (after && after->text.size() >= now->text.size() && c % 4 == 3){
            //  (The key may be at another place here. B takes a letter away too.)
            m_console.press({{"B"}}, HOLD_MS);
            m_console.wait(300);
        }
    }
    return false;
}
bool Keyboard::shift(bool on){
    for (int c = 0; c < 5; c++){
        const std::optional<State> now = state();
        if (!now || !now->open){
            return false;
        }
        if (now->shift == on){
            return true;
        }
        (void)tap_and_wait(KEY_SHIFT);
    }
    return false;
}
std::optional<char16_t> Keyboard::try_key(const std::u16string& before, size_t key, bool with_shift){
    //  (A tap can get lost.)
    for (int c = 0; c < 2; c++){
        if (!shorten(before.size()) || !shift(with_shift)){
            return std::nullopt;
        }
        const std::optional<State> now = tap_and_wait({keys()[key].x, keys()[key].y});
        if (!now || now->text.compare(0, before.size(), before) != 0){
            return std::nullopt;
        }
        if (now->text.size() > before.size()){
            m_something_came = true;
            const char16_t came = now->text[before.size()];
            m_known.emplace(came, std::pair(key, with_shift));
            return now->text.size() == before.size() + 1 ? came : (char16_t)0;
        }
    }
    return (char16_t)0;
}
bool Keyboard::type(const std::u16string& before, char16_t letter){
    //  The key that gave it before, the one of the English keyboard, and then the others.
    std::vector<std::pair<size_t, bool>> order;
    const auto add = [&](size_t key, bool with_shift, bool first = false){
        const std::pair<size_t, bool> one{key, with_shift};
        if (std::find(order.begin(), order.end(), one) == order.end()){
            order.insert(first ? order.begin() : order.end(), one);
        }
    };
    const auto english = [&](char16_t what) -> std::optional<std::pair<size_t, bool>>{
        for (size_t c = 0; c < keys().size(); c++){
            if (keys()[c].low == what || keys()[c].high == what){
                return std::pair(c, keys()[c].low != what);
            }
        }
        return std::nullopt;
    };
    const auto known = m_known.find(letter);
    const auto known_other = m_known.find(other_case(letter));
    if (known != m_known.end()){
        add(known->second.first, known->second.second);
    }else if (known_other != m_known.end()){
        add(known_other->second.first, !known_other->second.second);
    }
    const auto normal = english(letter);
    const bool with_shift = normal && normal->second;
    if (normal){
        add(normal->first, with_shift);
    }

    std::set<std::pair<size_t, bool>> tried;
    for (size_t round = 0; round < 110; round++){
        if (order.empty()){
            //  Any other key. (A letter needs Shift or not as in English, a sign perhaps not.)
            for (const bool other : {false, true}){
                for (size_t c = 0; c < keys().size() && order.empty() && (!other || !is_letter(letter)); c++){
                    const std::pair<size_t, bool> one{c, with_shift != other};
                    const bool gives_another = std::any_of(m_known.begin(), m_known.end(), [&](const auto& seen){ return seen.second == one; });
                    if (keys()[c].low != u' ' && !tried.contains(one) && !gives_another){
                        add(one.first, one.second);
                    }
                }
            }
            if (order.empty()){
                return false;
            }
        }
        const auto [key, high] = order.front();
        order.erase(order.begin());
        if (!tried.insert({key, high}).second){
            continue;
        }
        const std::optional<char16_t> came = try_key(before, key, high);
        if (!came){
            return false;
        }
        if (*came == letter){
            return true;
        }
        if (!m_something_came && tried.size() >= 4){
            m_console.log("The keys of the keyboard do nothing when they are touched.", Say::BAD);
            return false;
        }
        if (*came != 0 && is_letter(letter)){
            //  Two letters have changed places (Y and Z, Q and A, ...)?
            if (const auto place = english(*came)){
                add(place->first, with_shift, true);
            }
        }
        if (*came != 0 && *came == other_case(letter)){
            add(key, !high, true);
        }
    }
    return false;
}
bool Keyboard::type(const std::u16string& name){
    for (int c = 0; c < 4; c++){
        const std::optional<State> now = state();
        if (!now || !now->open){
            return false;
        }
        if (now->page == 1){
            break;
        }
        m_console.log("Another page of the keyboard is up (" + std::to_string(now->page) + "): back to the letters.", Say::PLAIN);
        (void)tap_and_wait(KEY_LETTERS);
    }
    for (int round = 0; round < 3; round++){
        if (!shorten(0)){
            m_console.log("The name that is there cannot be taken away.", Say::BAD);
            return false;
        }
        size_t done = 0;
        while (done < name.size() && type(name.substr(0, done), name[done])){
            done++;
        }
        const std::optional<State> now = state();
        if (!now || !now->open){
            m_console.log("The keyboard closed while the name was typed.", Say::BAD);
            return false;
        }
        if (done == name.size() && now->text == name){
            return true;
        }
        m_console.log(
            "Letter " + std::to_string(std::min(done + 1, name.size())) + " of " + std::to_string(name.size()) + " does not arrive as it should. Once more from the start.",
            Say::BAD
        );
        if (!m_something_came){
            return false;
        }
    }
    return false;
}
bool Keyboard::finish(){
    for (int c = 0; c < 5; c++){
        tap(KEY_DONE, 200);
        if (c >= 3){
            //  (The cursor of the keyboard goes to the key that was touched last.)
            m_console.wait(300);
            m_console.press({{"A"}}, HOLD_MS);
        }
        const double until = m_console.now() + 3000;
        while (m_console.now() < until){
            m_console.wait(150);
            const std::optional<State> now = state();
            if (!now || !now->open){
                return true;
            }
        }
    }
    return false;
}


}   //  namespace



const char* language_name(Language language){
    switch (language){
    case Language::JAPANESE:            return "Japanese";
    case Language::ENGLISH:             return "English";
    case Language::FRENCH:              return "French";
    case Language::ITALIAN:             return "Italian";
    case Language::GERMAN:              return "German";
    case Language::SPANISH:             return "Spanish";
    case Language::KOREAN:              return "Korean";
    case Language::CHINESE_SIMPLIFIED:  return "Simplified Chinese";
    case Language::CHINESE_TRADITIONAL: return "Traditional Chinese";
    }
    return "an unknown language";
}

std::string problem_with_name(const std::string& name){
    std::string wrong;
    const std::optional<std::u16string> letters = letters_of(name, wrong);
    return
        !letters ? "The keyboard of the game does not have this sign: " + wrong :
        letters->empty() ? "The name is empty." :
        letters->size() > MOST_LETTERS ? "The name is too long: the game takes 12 letters at most." :
        letters->front() == u' ' || letters->back() == u' ' ? "The name begins or ends with a space." : "";
}


FirstScreens::FirstScreens(UsumRng::Console& console, World& world)
    : m_console(console)
    , m_world(world)
{}

std::optional<Language> FirstScreens::language(){
    const auto bytes = m_world.bytes(LANGUAGE_NOW, 1);
    return bytes && (*bytes)[0] < TEXT_LANGUAGES.size() ? std::optional(TEXT_LANGUAGES[(*bytes)[0]]) : std::nullopt;
}

bool FirstScreens::known_keyboard_is_open(){
    //  (The one that was open last goes first.)
    std::vector<uint32_t> all = m_keyboards;
    std::stable_partition(all.begin(), all.end(), [&](uint32_t address){ return address == m_keyboard; });
    m_keyboard = 0;
    for (const uint32_t address : all){
        const auto state = Keyboard(m_console, m_world, address).state();
        if (state && state->open){
            m_keyboard = address;
            return true;
        }
    }
    return false;
}
bool FirstScreens::find_keyboard(bool thoroughly){
    if (known_keyboard_is_open()){
        return true;
    }
    const uint32_t base = address_of(parts_of(m_world), "StrInput");
    if (base == 0){
        return false;
    }
    const auto take = [&](uint32_t address){
        const auto state = Keyboard(m_console, m_world, address).state();
        if (!state){
            return false;
        }
        if (std::find(m_keyboards.begin(), m_keyboards.end(), address) == m_keyboards.end() && m_keyboards.size() < 8){
            m_keyboards.emplace_back(address);
            m_keyboard_near = address - (address - HEAP_START) % PIECE;
            //  (Without its text: numbers from 64 on are not in it.)
            m_console.log(
                "A keyboard is in the memory at " + hex(address) + (state->open ? ", open" : ", closed") + ", from +54: " +
                shorter(m_world.numbers_of(address + TEXT_PAGE, 0x60)), Say::PLAIN
            );
        }
        return state->open;
    };
    if (m_world.can_search()){
        //  Where the last one was, and where the objects of these screens were on a real 2DS.
        const auto look = [&](uint32_t start, uint32_t end){
            if (m_keyboard == 0){
                m_keyboard = search_for(m_console, base + KEYBOARD_TEXT, take, start, std::min(end, HEAP_END)).value_or(0);
            }
        };
        const uint32_t near_by = m_keyboard_near;
        if (near_by > HEAP_START){
            look(near_by, near_by + PIECE);
        }
        look(HEAP_START, HEAP_START + PIECE);
        if (thoroughly){
            look(HEAP_START + PIECE, HEAP_END);
        }
    }else if (const auto frame = m_world.find_object("StrInput", KEYBOARD_FRAME)){
        const uint32_t text = word(m_world, *frame + FRAME_TEXT);
        m_keyboard = take(text) ? text : 0;
    }
    if (m_keyboard == 0 && thoroughly){
        m_console.log(m_keyboards.empty() ? "The keyboard is not found in the memory." : "The keyboard is in the memory, but it is not open.", Say::PLAIN);
    }
    return m_keyboard != 0;
}
void FirstScreens::photo_is_done(){
    m_photo_done = true;
    m_keyboard_since = m_console.now();
    m_keyboard_searches = 0;
}

FirstScreens::Screen FirstScreens::look(){
    const Screen ret = which_screen();
    if (ret != m_by_hand){
        m_by_hand = Screen::NONE;
    }
    return ret;
}
FirstScreens::Screen FirstScreens::which_screen(){
    const std::vector<std::string> modules = m_world.modules();
    const auto has = [&](const char* name){ return std::find(modules.begin(), modules.end(), name) != modules.end(); };
    const bool photos = has("HeroSelect");
    m_photo_done &= photos;
    if (!has("StrInput")){
        m_keyboard = 0;
        m_keyboards.clear();
        m_keyboard_since = -1;
        m_keyboard_searches = 0;
        m_keyboard_done = false;
    }
    if (has("LangSelect")){
        return Screen::LANGUAGE;
    }
    if (has("StrInput")){
        //  It can be loaded before the keyboard is up (on a real 2DS together with the photos),
        //  and still be there after it.
        const double now = m_console.now();
        if (m_keyboard_since < 0){
            m_keyboard_since = now;
            m_keyboard_looked = -1;
        }
        const double since = now - m_keyboard_since;
        bool open = known_keyboard_is_open();
        if (!open && (m_keyboard_looked < 0 || now - m_keyboard_looked > (m_keyboard_done ? 6000 : 1500))){
            //  (While the photos are up that is only for when the player does them by hand.)
            const bool thoroughly =
                !m_keyboard_done && m_keyboard_searches < (has("FieldRo") ? 1 : 6) &&
                (!photos || m_photo_done ? since > 2000 + 10000 * m_keyboard_searches : m_by_hand == Screen::PHOTO && since > 30000 * (m_keyboard_searches + 1));
            m_keyboard_searches += thoroughly;
            open = find_keyboard(thoroughly);
            m_keyboard_looked = m_console.now();
        }
        if (open){
            if (photos && !m_photo_done){
                photo_is_done();
            }
            return Screen::KEYBOARD;
        }
        //  It should be there, but cannot be seen: type_name() says so.
        if (!photos && !has("FieldRo") && !m_keyboard_done && m_keyboards.empty() && m_keyboard_searches >= 3){
            return Screen::KEYBOARD;
        }
    }
    return
        photos && !m_photo_done ? Screen::PHOTO :
        has("TitleMenu") ? Screen::TITLE_MENU : Screen::NONE;
}


bool FirstScreens::go_on_until_gone(const char* module, const std::function<bool()>& wrong, const std::function<bool(int)>& past, int most){
    for (int c = 0; c < most; c++){
        m_console.press({{"A"}}, HOLD_MS);
        const double until = m_console.now() + NEXT_A_MS;
        while (m_console.now() < until){
            m_console.wait(200);
            if (!m_world.has_module(module)){
                m_console.log(std::string(module) + " is gone after " + std::to_string(c + 1) + " times A.", Say::PLAIN);
                return true;
            }
        }
        if (past && past(c + 1)){
            return true;
        }
        if (wrong()){
            m_console.press({{"B"}}, HOLD_MS);
            m_console.wait(NEXT_A_MS);
            return false;
        }
    }
    m_console.log(std::string(module) + " is still there after " + std::to_string(most) + " times A.", Say::BAD);
    return false;
}


bool FirstScreens::choose_language(Language language){
    const char* const SCREEN = "LangSelect";
    if (!m_world.has_module(SCREEN)){
        m_console.log("The screen for the language is not up.", Say::BAD);
        return false;
    }
    const std::string name = language_name(language);
    const std::optional<Language> before = this->language();
    m_console.log(
        "The screen for the language: " + name + " is wanted. The game writes its texts in " +
        (before ? std::string(language_name(*before)) : std::string("a language that is not known")) + " now.", Say::STEP
    );

    const auto by_hand = [&](const std::string& why){
        m_console.log(
            why + " The language cannot be changed later, so the program does not press A. Choose " + name +
            " yourself with the D-pad and A, and then \"Begin Game\".", Say::BAD
        );
        m_by_hand = Screen::LANGUAGE;
        return false;
    };
    Cursor cursor(m_console, m_world, SCREEN, {LANGUAGE_UPPER, LANGUAGE_FRAME});
    //  The last word of the game before the choice is final: the language that it writes in.
    bool first_a = true;
    const auto wrong = [&]{
        if (first_a){
            cursor.log_numbers("after the first A");
            first_a = false;
        }
        const std::optional<Language> now = this->language();
        if (now && now != before && now != language){
            m_console.log(std::string("The game writes in ") + language_name(*now) + " now, and not in " + name + ": back.", Say::BAD);
            return true;
        }
        return false;
    };
    const auto choose = [&]{
        if (language == Language::JAPANESE){
            m_console.log("The game asks for hiragana or kanji after Japanese: the program takes the first one.", Say::PLAIN);
        }
        if (!go_on_until_gone(SCREEN, wrong)){
            return false;
        }
        std::optional<Language> now;
        for (int c = 0; c < 20; c++){
            now = this->language();
            if (now == language){
                m_console.log("The language is " + name + ".", Say::GOOD);
                return true;
            }
            m_console.wait(250);
        }
        //  (The save has it too, with the numbers of "Language".)
        const auto saved = m_world.bytes(UsumRng::Address::TRAINER + TRAINER_LANGUAGE, 1);
        if (saved && (*saved)[0] == (uint8_t)language){
            m_console.log("The language in the save is " + name + ".", Say::GOOD);
            return true;
        }
        m_console.log(
            "The screen for the language is gone, but the game writes in " + std::string(now ? language_name(*now) : "a language that is not known") +
            " and not in " + name + ". To choose again, close the game and start it before anything is saved.", Say::BAD
        );
        return false;
    };

    if (!cursor.wait_for_objects()){
        //  Nothing is pressed yet, so the cursor is where the game put it.
        if (before == language){
            m_console.log("The cursor cannot be seen. The game begins with the language that it writes in, so the program takes that one.", Say::PLAIN);
            return choose();
        }
        return by_hand("The cursor of the language screen cannot be seen in the memory.");
    }
    cursor.log_numbers("at the start");

    //  The list as the game has it, and the cursor in it. Empty: it is not there as expected.
    const auto list_of_game = [&]{
        std::vector<Language> ret;
        const uint32_t object = cursor.object(LANGUAGE_UPPER);
        const auto bytes = object == 0 ? std::nullopt : m_world.bytes(object + LANGUAGE_LIST, LANGUAGE_EACH * LIST.size());
        for (size_t c = 0; bytes && c < LIST.size(); c++){
            const Language one = (Language)u32_at(*bytes, LANGUAGE_EACH * c);
            if (place_in_list(one) < (int)LIST.size() && std::find(ret.begin(), ret.end(), one) == ret.end()){
                ret.emplace_back(one);
            }
        }
        return ret.size() == LIST.size() ? ret : std::vector<Language>();
    };
    const auto choose_in_list = [&]{
        const std::vector<Language> list = list_of_game();
        if (list.empty()){
            return false;
        }
        const int place = (int)(std::find(list.begin(), list.end(), language) - list.begin());
        for (int c = 0; c < 3 && m_world.has_module(SCREEN); c++){
            if (!cursor.take_known(LANGUAGE_UPPER, LANGUAGE_CURSOR, (int)list.size(), 1)){
                //  The question whether to begin with a language can be up: back to the list.
                m_console.log("The cursor in the list of the game does not go along with the D-pad.", Say::PLAIN);
                m_console.press({{"B"}}, HOLD_MS);
                m_console.wait(1500);
                continue;
            }
            if (!cursor.go_to(place)){
                continue;
            }
            m_console.log(
                "The cursor is at place " + std::to_string(place + 1) + " of " + std::to_string(list.size()) + " in the list of the game, " + name + ".", Say::PLAIN
            );
            if (choose()){
                return true;
            }
        }
        return false;
    };
    if (choose_in_list()){
        return true;
    }
    if (!m_world.has_module(SCREEN)){
        return false;
    }

    bool moved = false;
    int own_tries = 2;
    const double since = m_console.now();
    for (int tries = 0; tries < 5 && m_console.now() - since < LONGEST_TRY_MS; tries++){
        if (tries == 4 && cursor.is_fast()){
            (void)cursor.find_objects(true, true);
        }
        cursor.look_at_own(tries < own_tries);
        if (!cursor.learn(true)){
            own_tries = cursor.saw_nothing() ? 1 : own_tries;
            //  (The screen can still be coming.)
            m_console.wait(1000);
            continue;
        }
        moved = true;
        if (!cursor.measure()){
            m_console.log("The number that went along with the D-pad is not the cursor after all.", Say::PLAIN);
            continue;
        }
        int places = cursor.could_be((int)LIST.size()) ? (int)LIST.size() : cursor.rows() * cursor.columns();
        if (places == 2){
            //  The question whether to begin with this language. B goes back.
            m_console.log("A question with two answers can be up: back to the list of languages.", Say::PLAIN);
            m_console.press({{"B"}}, HOLD_MS);
            m_console.wait(1500);
            (void)cursor.find_objects(false, true);
            continue;
        }

        if (places < (int)LIST.size() && cursor.columns() == 1){
            //  Is it the place on the screen of a list that moves along? Then the D-pad still
            //  does something after the last one.
            cursor.look_around();
            const int after = cursor.press_to_the_end("UP") >= 0 && cursor.go_to(places - 1) ? cursor.press_to_the_end("DOWN") : 0;
            const int wanted = place_in_list(language);
            if (places + after == (int)LIST.size() && cursor.press_to_the_end("UP") >= 0 && cursor.go_to(std::min(wanted, places - 1))){
                m_console.log("The list moves along: " + std::to_string(places) + " of 9 languages are on the screen.", Say::PLAIN);
                int lost = 0;
                for (int c = places - 1; c < wanted && lost <= 3;){
                    if (cursor.press_and_see("DOWN")){
                        c++;
                    }else{
                        lost++;
                    }
                }
                if (lost <= 3 && choose()){
                    return true;
                }
            }
            return by_hand("The list has " + std::to_string(places) + " places, and 9 are expected.");
        }

        //  Once through the list: the game may show which language is where.
        std::vector<Cursor::Picture> pictures;
        std::vector<int> spoken;
        for (int c = 0; c < places && cursor.go_to(c); c++){
            pictures.emplace_back(cursor.take());
            const auto bytes = m_world.bytes(LANGUAGE_NOW, 1);
            spoken.emplace_back(bytes ? (*bytes)[0] : -1);
        }
        if (pictures.size() < LIST.size() && (int)pictures.size() < places){
            m_console.log("The cursor does not go through the whole list.", Say::PLAIN);
            continue;
        }
        //  (The last row can be shorter.)
        places = (int)pictures.size();
        //  "numbers": 9 different ones, which are those of the languages, in the order of the
        //  texts or of the save.
        const auto languages_by = [](const std::vector<int>& numbers){
            std::vector<Language> ret;
            const std::set<int> all(numbers.begin(), numbers.end());
            //  (1 to 9 from the top is only a count.)
            if (all.size() != 9 || std::is_sorted(numbers.begin(), numbers.end())){
                return ret;
            }
            const bool texts = *all.rbegin() == 9 && (*all.begin() == 1 || (*all.begin() == 0 && !all.contains(1)));
            const bool save = all == std::set<int>{1, 2, 3, 4, 5, 7, 8, 9, 10};
            for (const int number : numbers){
                if (texts){
                    ret.emplace_back(TEXT_LANGUAGES[(size_t)number]);
                }else if (save){
                    ret.emplace_back((Language)number);
                }
            }
            return ret;
        };
        std::vector<Language> list = languages_by(spoken);
        std::string source = list.empty() ? "" : "the language that the game writes in";
        for (size_t piece = 0; piece < cursor.pieces() && list.empty() && places == 9; piece++){
            for (size_t at = 0; at < cursor.bytes_of(piece) && list.empty(); at++){
                std::vector<int> numbers;
                for (const Cursor::Picture& picture : pictures){
                    numbers.emplace_back(at < picture[piece].size() ? picture[piece][at] : -1);
                }
                list = languages_by(numbers);
                source = list.empty() ? "" : cursor.name_of(piece, at);
            }
        }
        int place = place_in_list(language);
        if (!list.empty()){
            const int seen = (int)(std::find(list.begin(), list.end(), language) - list.begin());
            m_console.log(
                "The order of the languages in the memory (" + source + ") is " +
                (std::equal(list.begin(), list.end(), LIST.begin(), LIST.end()) ? "as expected." : "another one than expected. It is believed."), Say::PLAIN
            );
            if (seen >= (int)list.size()){
                return by_hand(name + " is not in that list.");
            }
            place = seen;
        }else if (places != (int)LIST.size()){
            m_console.log(
                "The list has " + std::to_string(places) + " places, and 9 are expected.", Say::BAD
            );
            //  (From English to Italian nothing can come in between: only Japanese can be there twice.)
            if (place > place_in_list(Language::ITALIAN)){
                return by_hand("It is not sure which place is " + name + ".");
            }
        }
        if (!cursor.go_to(place)){
            m_console.log("The cursor does not get to place " + std::to_string(place + 1) + ".", Say::PLAIN);
            continue;
        }
        m_console.log("The cursor is at place " + std::to_string(place + 1) + " of " + std::to_string(places) + ", " + name + ".", Say::PLAIN);
        //  Does the game write in the language of the cursor already? Then it has to be this one.
        if (std::set<int>(spoken.begin(), spoken.end()).size() > 1){
            for (int c = 0; c < 10 && this->language() != language; c++){
                m_console.wait(200);
            }
            if (this->language() != language){
                return by_hand("The game does not write in " + name + " at that place.");
            }
        }
        if (choose()){
            return true;
        }
        cursor.log_numbers("after all of that");
        if (!m_world.has_module(SCREEN)){
            return false;
        }
    }

    //  No number goes along with the cursor. Then the presses are counted, from the top of the
    //  list.
    cursor.log_numbers("after the D-pad");
    cursor.look_around();
    if (moved){
        return by_hand("The program cannot see where the cursor of the language screen is.");
    }
    //  (Only when one press is one place: nine places from the top to the end.)
    if (cursor.press_to_the_end("UP") < 0 || cursor.press_to_the_end("DOWN") != (int)LIST.size() - 1 || cursor.press_to_the_end("UP") < 0){
        return by_hand("The program cannot see where the cursor of the language screen is.");
    }
    m_console.log("The cursor cannot be read. The program counts the presses, from the top of the list.", Say::PLAIN);
    int place = 0;
    const int wanted = place_in_list(language);
    int lost = 0;
    //  (Once down and up again: does the game take the D-pad at all?)
    for (int c = 0; c < 2; c++){
        const bool down = (place == 0) == (c == 0);
        for (lost = 0; !cursor.press_and_see(down ? "DOWN" : "UP");){
            if (++lost > 3){
                return by_hand("The cursor of the language screen does not follow the D-pad, as far as the program can see.");
            }
        }
    }
    for (lost = 0; place != wanted;){
        const bool down = wanted > place;
        if (cursor.press_and_see(down ? "DOWN" : "UP")){
            place += down ? 1 : -1;
        }else if (++lost > 3){
            return by_hand("The presses cannot be counted.");
        }
    }
    return choose();
}


bool FirstScreens::choose_photo(int photo){
    const char* const SCREEN = "HeroSelect";
    if (photo < 0 || photo > 7 || !m_world.has_module(SCREEN)){
        m_console.log("The screen with the photos is not up.", Say::BAD);
        return false;
    }
    m_console.log("The screen with the photos: number " + std::to_string(photo + 1) + " is wanted.", Say::STEP);
    const auto by_hand = [&](const std::string& why){
        m_console.log(why + " This cannot be changed later, so the program does not press A. Choose a photo yourself with the D-pad and A, and then Yes.", Say::BAD);
        m_by_hand = Screen::PHOTO;
        return false;
    };
    //  The next screen: this part of the game can still be loaded then.
    const auto is_past = [&](bool thoroughly){
        if (!find_keyboard(thoroughly)){
            return false;
        }
        m_console.log("The keyboard for the name is up: the photo was chosen.", Say::GOOD);
        photo_is_done();
        return true;
    };
    Cursor cursor(m_console, m_world, SCREEN, {PHOTO_UPPER, PHOTO_FRAME});
    const auto choose = [&]{
        const auto past = [&](int pressed){
            if (pressed == 1){
                cursor.log_numbers("after the first A");
            }
            return is_past(pressed == 5);
        };
        if (!go_on_until_gone(SCREEN, []{ return false; }, past, MOST_A_PHOTO)){
            cursor.log_numbers("after all of that");
            m_console.log(
                "The game does not go on from the photos, as far as the program can see. Look at the 3DS. Is the keyboard for the name up? Then type the name yourself, and "
                "touch the key for done.", Say::BAD
            );
            m_by_hand = Screen::PHOTO;
            return false;
        }
        //  What the game made of it. (It writes it in the save, perhaps only later.)
        const auto girl = m_world.bytes(UsumRng::Address::TRAINER + TRAINER_GIRL, 1);
        const auto looks = m_world.bytes(UsumRng::Address::TRAINER + TRAINER_LOOKS, 1);
        if (girl && looks){
            const int skin = (*looks)[0] >> 2 & 7;
            m_console.log(
                "The photo was chosen. In the save now: " + std::string((*girl)[0] == 0 ? "a boy" : "a girl") + ", skin " + std::to_string(skin / 2 + 1) +
                " of 4 (expected " + std::to_string(photo % 4 + 1) + ", when the game has written it already).", Say::GOOD
            );
        }
        return true;
    };

    if (!cursor.wait_for_objects()){
        if (is_past(true)){
            return true;
        }
        if (photo == 0){
            m_console.log("The cursor cannot be seen. It should be at the first photo.", Say::PLAIN);
            return choose();
        }
        return by_hand("The cursor of the photos cannot be seen in the memory.");
    }
    cursor.log_numbers("at the start");

    //  Where the cursor was on a real 2DS. -1: that object is not there. 0 to 7: a photo.
    //  None: the list is there, but it does not take the D-pad now.
    constexpr int NONE = 1000;
    const auto known_place = [&]{
        const uint32_t object = cursor.object(PHOTO_UPPER);
        const auto bytes = object == 0 ? std::nullopt : m_world.bytes(object + PHOTO_CURSOR, 4);
        const uint32_t place = bytes ? u32_at(*bytes, 0) : 0;
        return !bytes ? -1 : place < (uint32_t)(PHOTO_ROWS * PHOTO_COLUMNS) ? (int)place : place == 0xffffffff ? NONE : -1;
    };
    //  The screen can still be coming, or another one is up: the keyboard, or a question. B goes
    //  back from a question: to the photos, or to the keyboard.
    for (int c = 0; c < 3 && known_place() == NONE; c++){
        const double until = m_console.now() + (c == 0 ? 8000 : 1000);
        while (known_place() == NONE && m_console.now() < until){
            m_console.wait(400);
        }
        if (known_place() != NONE){
            break;
        }
        if (is_past(c == 0)){
            return true;
        }
        m_console.log("The photos do not take the D-pad: a question can be up. Back with B.", Say::PLAIN);
        m_console.press({{"B"}}, HOLD_MS);
        m_console.wait(BACK_MS);
    }
    if (is_past(false)){
        return true;
    }
    for (int c = 0; c < 2 && known_place() >= 0 && known_place() != NONE; c++){
        if (!cursor.take_known(PHOTO_UPPER, PHOTO_CURSOR, PHOTO_ROWS, PHOTO_COLUMNS)){
            m_console.log("The cursor is not where it was on a real 2DS, or the photos do not take the D-pad yet.", Say::PLAIN);
            m_console.wait(1500);
            continue;
        }
        if (!cursor.go_to(photo)){
            continue;
        }
        m_console.log("The cursor is at photo " + std::to_string(photo + 1) + " of 8, where it was on a real 2DS.", Say::PLAIN);
        return choose();
    }

    bool moved = false;
    //  (Of two numbers one can be somewhere else.)
    int own_tries = 2;
    bool looked = false;
    const double since = m_console.now();
    for (int tries = 0; tries < 5 && m_console.now() - since < LONGEST_TRY_MS; tries++){
        if (tries == 4 && cursor.is_fast()){
            (void)cursor.find_objects(true, true);
        }
        cursor.look_at_own(tries < own_tries);
        if (!cursor.learn(false)){
            own_tries = cursor.saw_nothing() ? 1 : own_tries;
            if (is_past(!looked)){
                return true;
            }
            looked = true;
            m_console.wait(1000);
            continue;
        }
        moved = true;
        if (!cursor.measure()){
            m_console.log("The number that went along with the D-pad is not the cursor after all.", Say::PLAIN);
            continue;
        }
        const int places = cursor.could_be(8) ? 8 : cursor.rows() * cursor.columns();
        if (places == 2){
            m_console.log("A question with two answers can be up: back to the photos.", Say::PLAIN);
            m_console.press({{"B"}}, HOLD_MS);
            m_console.wait(BACK_MS);
            //  (The question whether the name is right goes back to the keyboard.)
            if (is_past(false)){
                return true;
            }
            (void)cursor.find_objects(false, true);
            own_tries--;
            continue;
        }
        if (places != 8){
            m_console.log("There are " + std::to_string(places) + " places, and 8 are expected.", Say::BAD);
            own_tries--;
            continue;
        }
        if (!cursor.go_to(photo)){
            m_console.log("The cursor does not get to photo " + std::to_string(photo + 1) + ".", Say::PLAIN);
            continue;
        }
        m_console.log("The cursor is at photo " + std::to_string(photo + 1) + " of 8.", Say::PLAIN);
        return choose();
    }

    cursor.log_numbers("after the D-pad");
    cursor.look_around();
    //  Then the presses are counted, from the corner. (Only when the rows have an end.)
    const auto count = [&](const char* there, const char* back){
        return cursor.press_to_the_end(back) < 0 ? -1 : cursor.press_to_the_end(there);
    };
    const int right = moved ? -1 : count("RIGHT", "LEFT");
    const int down = right < 0 ? -1 : right == 7 ? 0 : count("DOWN", "UP");
    if (right < 0 || (right + 1) * (down + 1) != 8 || cursor.press_to_the_end("UP") < 0 || cursor.press_to_the_end("LEFT") < 0){
        return by_hand("The program cannot see where the cursor of the photos is.");
    }
    m_console.log(
        "The cursor cannot be read. The program counts the presses, from the first of " + std::to_string(down + 1) + " rows with " + std::to_string(right + 1) +
        " photos.", Say::PLAIN
    );
    int lost = 0;
    for (int rows = photo / (right + 1), columns = photo % (right + 1); rows + columns > 0;){
        if (cursor.press_and_see(rows > 0 ? "DOWN" : "RIGHT")){
            (rows > 0 ? rows : columns)--;
        }else if (++lost > 3){
            return by_hand("The presses cannot be counted.");
        }
    }
    return choose();
}


bool FirstScreens::type_name(const std::string& name){
    const std::string problem = problem_with_name(name);
    std::string wrong;
    const std::optional<std::u16string> letters = letters_of(name, wrong);
    if (!problem.empty() || !letters){
        m_console.log(problem, Say::BAD);
        return false;
    }
    if (!m_world.has_module("StrInput")){
        m_console.log("The keyboard is not up.", Say::BAD);
        return false;
    }
    m_console.log("The keyboard for the name: the program types " + std::to_string(letters->size()) + " letters.", Say::STEP);
    const std::optional<Language> language = this->language();
    if (
        language == Language::JAPANESE || language == Language::KOREAN || language == Language::CHINESE_SIMPLIFIED ||
        language == Language::CHINESE_TRADITIONAL
    ){
        m_console.log(std::string("The keyboard of the game in ") + language_name(*language) + " has other keys, which the program does not know. Type the name yourself.", Say::BAD);
        m_by_hand = Screen::KEYBOARD;
        return false;
    }
    //  It slides in.
    std::optional<Keyboard::State> state;
    for (int c = 0; c < 20 && !(state && state->open); c++){
        m_console.wait(c == 0 ? 100 : 400);
        if (find_keyboard(c == 2 || c == 10)){
            state = Keyboard(m_console, m_world, m_keyboard).state();
        }
    }
    if (!state || !state->open){
        m_console.log(
            std::string(m_keyboards.empty() ? "The keyboard cannot be found in the memory." : "The keyboard is there, but it is not open, or not as expected.") +
            " Type the name yourself.", Say::BAD
        );
        m_by_hand = Screen::KEYBOARD;
        for (const uint32_t address : m_keyboards){
            m_console.log("The numbers of the one at " + hex(address) + ": " + shorter(m_world.numbers_of(address + TEXT_PAGE, 0x60)), Say::PLAIN);
        }
        return false;
    }
    m_console.log(
        "The keyboard is at " + hex(m_keyboard) + ": page " + std::to_string(state->page) + ", Shift " + (state->shift ? "on" : "off") + ", " +
        std::to_string(state->text.size()) + " of " + std::to_string(state->limit) + " letters.", Say::PLAIN
    );
    if ((int)letters->size() > state->limit){
        m_console.log("This keyboard takes " + std::to_string(state->limit) + " letters at most.", Say::BAD);
        return false;
    }
    //  (In the first second it does not take every key.)
    m_console.wait(1200);
    Keyboard keyboard(m_console, m_world, m_keyboard);
    if (!keyboard.type(*letters)){
        m_console.log("The name could not be typed.", Say::BAD);
        return false;
    }
    m_console.log("The text on the keyboard is the name.", Say::PLAIN);
    if (!keyboard.finish()){
        m_console.log("The key for \"done\" does not close the keyboard.", Say::BAD);
        return false;
    }
    //  Back at once: the game does not take this name.
    m_console.wait(1000);
    const auto after = keyboard.state();
    if (after && after->open){
        m_console.log("The keyboard is back: the game does not take this name.", Say::BAD);
        return false;
    }
    m_keyboard_done = true;
    m_console.log("The name was typed, and the keyboard is closed. The game asks whether it is right: A is Yes.", Say::GOOD);
    return true;
}

std::optional<bool> FirstScreens::name_in_save(const std::string& name){
    std::string wrong;
    const std::optional<std::u16string> letters = letters_of(name, wrong);
    const auto bytes = m_world.bytes(UsumRng::Address::TRAINER + TRAINER_NAME, 26);
    if (!letters || !bytes || ((*bytes)[0] == 0 && (*bytes)[1] == 0)){
        return std::nullopt;
    }
    std::u16string saved;
    for (size_t c = 0; c < 13; c++){
        const char16_t letter = (char16_t)((*bytes)[2 * c] | (*bytes)[2 * c + 1] << 8);
        if (letter == 0){
            break;
        }
        saved += letter;
    }
    return saved == *letters;
}


}
}
}
