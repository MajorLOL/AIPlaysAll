/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: questions and menus while the player is in the world
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Nothing here counts on a press: after each one it looks whether it did something, and
 *  tries again with a limit.
 *
 */

#include <algorithm>
#include <cstdio>
#include <string_view>
#include "UsumStory_FieldMenus.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumStory{


namespace{


using Say = UsumRng::Console::Say;

//  ---- Version 1.2 of the games. Facts out of usum-onescreen (measured in the running
//  game) and Solstice (the names of the classes); see CREDITS.md.

//  The manager of the scenes: first a stack of eight, those that get the buttons.
constexpr uint32_t SCENES = 0x6a599c;
constexpr size_t STACK = 8;
constexpr uint32_t GAME = 0x6a59c4;
constexpr uint32_t GAME_DATA = 0x24;
constexpr uint32_t DATA_SAVE = 0x04;

//  The data that is saved: each part is an object with a class.
constexpr uint32_t CLASS_SAVE = 0x64f4a0;
constexpr uint32_t SAVE_STORY = 0x15d8;
constexpr uint32_t CLASS_STORY = 0x64c1cc;
constexpr uint32_t WORK_STARTER = 148;
constexpr uint32_t SAVE_MENU = 0x3ae0;
constexpr uint32_t CLASS_MENU = 0x64f510;
constexpr uint32_t SAVE_OPTIONS = 0x3b30;
constexpr uint32_t CLASS_OPTIONS = 0x64f064;

//  Windows with answers. All questions of the world are a LIST (the part FieldRo uses no
//  other); the menus of the lower screen have a MENU_WINDOW.
constexpr uint32_t CLASS_LIST = 0x647b9c;
constexpr uint32_t CLASS_MENU_WINDOW = 0x6487c0;
constexpr uint32_t MENU_WINDOW_ANSWERS = 0x158;
constexpr uint32_t CLASS_TEXT = 0x64787c;
constexpr uint32_t CLASS_STRING = 0x64b0bc;
//  In all of them: shown or not.
constexpr uint32_t VIEW_SHOWN = 0x6c;
//  In that part of each window are its place in the tree, and who it belongs to.
constexpr size_t VIEW_TREE = 0x34;
constexpr size_t VIEW_TREE_END = 0x50;
//  In parts of the game that are loaded when they are needed.
constexpr uint32_t FIELD_WINDOWS = 0xd5fb0;
constexpr uint32_t CONFIG_FRAME = 0x62fc;
constexpr uint32_t REPORT = 0x180b4;
constexpr uint32_t REPORT_OWNER = 0x1814c;
constexpr uint32_t OWNER_REPORT = 0x78;
constexpr uint32_t REPORT_ANSWER = 0xe8;

constexpr uint32_t FIRST_MODULE = 0x6df000;
constexpr uint32_t HEAP_START = 0x30000000;
constexpr uint32_t HEAP_END = 0x34184000;
constexpr size_t MOST_BYTES = 512;

//  The entry of the X menu, and the place of the six entries of a page.
constexpr int ENTRY_OPTIONS = 11;
constexpr int SLOT_X[2] = {88, 230};
constexpr int SLOT_Y[3] = {48, 108, 168};

constexpr int HOLD_MS = 90;
//  The D-pad is held shorter at first: the list of languages at the start of the game goes on
//  while it is held. And down to this where the cursor still goes too far.
constexpr int PAD_MS = 50;
constexpr int SHORTEST_MS = 20;
constexpr int MOST_ANSWERS = 16;


uint32_t u32_at(const std::vector<uint8_t>& bytes, size_t at){
    return at + 4 > bytes.size() ? 0 :
        (uint32_t)bytes[at] | ((uint32_t)bytes[at + 1] << 8) | ((uint32_t)bytes[at + 2] << 16) | ((uint32_t)bytes[at + 3] << 24);
}
bool in_heap(uint32_t address){
    return address >= HEAP_START && address < HEAP_END && address % 4 == 0;
}
std::string hex(uint32_t value){
    char text[12];
    snprintf(text, sizeof(text), "%x", (unsigned)value);
    return text;
}
std::string number(double value){
    return std::to_string((long long)value);
}


//  ---- Which number goes along with the presses

//  What was pressed between two looks: to the next one, back, or nothing. LATE: nothing,
//  but the last press may only work now.
enum class Step{ NOTHING, NEXT, BACK, LATE_NEXT, LATE_BACK };

struct Followed{
    int next = 0;       //  how often it moved with a press
    int back = 0;
    int stays = 0;      //  presses to the next one without a move, since the last move
    bool wrapped = false;
    int lowest = 0;
    int highest = 0;
    int last = 0;
};
//  std::nullopt: it is not the number of an answer.
std::optional<Followed> follow(const std::vector<uint8_t>& values, const std::vector<Step>& steps){
    Followed ret;
    ret.lowest = *std::min_element(values.begin(), values.end());
    ret.highest = *std::max_element(values.begin(), values.end());
    ret.last = values.back();
    if (ret.highest >= MOST_ANSWERS || ret.highest == ret.lowest){
        return std::nullopt;
    }
    for (size_t c = 0; c < steps.size(); c++){
        const int from = values[c];
        const int to = values[c + 1];
        const bool next = steps[c] == Step::NEXT || steps[c] == Step::LATE_NEXT;
        const bool back = steps[c] == Step::BACK || steps[c] == Step::LATE_BACK;
        if (from == to){
            ret.stays += steps[c] == Step::NEXT;
            continue;
        }
        const bool around = next ? from == ret.highest && to == 0 : back && from == 0 && to == ret.highest;
        if (!around && !(next && to == from + 1) && !(back && to == from - 1)){
            return std::nullopt;
        }
        //  (Of two answers the way around is also the way back.)
        ret.wrapped |= around;
        ret.next += next;
        ret.back += back;
        if (next){
            ret.stays = 0;
        }
    }
    return ret;
}


//  ---- The names of the first Pokemon in the languages of the game

struct StarterName{
    int starter;
    std::u16string_view name;
};
constexpr StarterName STARTER_NAMES[] = {
    {0, u"Rowlet"}, {0, u"Brindibou"}, {0, u"Bauz"}, {0, u"\u30E2\u30AF\u30ED\u30FC"}, {0, u"\uB098\uBAB0\uBE7C\uBBF8"},
    {0, u"\u6728\u6728\u67AD"}, {0, u"\u6728\u6728\u689F"},
    {1, u"Litten"}, {1, u"Flamiaou"}, {1, u"Flamiau"}, {1, u"\u30CB\u30E3\u30D3\u30FC"}, {1, u"\uB0D0\uC624\uBD88"}, {1, u"\u706B\u6591\u55B5"},
    {2, u"Popplio"}, {2, u"Otaquin"}, {2, u"Robball"}, {2, u"\u30A2\u30B7\u30DE\u30EA"}, {2, u"\uB204\uB9AC\uACF5"},
    {2, u"\u7403\u7403\u6D77\u72EE"}, {2, u"\u7403\u7403\u6D77\u7345"},
};
constexpr const char* STARTERS[3] = {"Rowlet", "Litten", "Popplio"};


//  ---- The options: the bits of one word, in the order of the screen

struct OptionRow{
    const char* name;
    int shift;
    uint32_t mask;
    int values;
};
constexpr OptionRow OPTION_ROWS[5] = {
    {"text speed", 0, 3, 3}, {"battle effects", 2, 1, 2}, {"battle style", 3, 1, 2}, {"button mode", 13, 3, 2}, {"party or box", 15, 1, 2},
};
int option_of(uint32_t word, const OptionRow& row){
    return (int)(word >> row.shift & row.mask);
}
uint32_t with_option(uint32_t word, const OptionRow& row, int value){
    return (word & ~(row.mask << row.shift)) | (uint32_t)value << row.shift;
}
std::string options_text(uint32_t word){
    static constexpr const char* NAMES[5][3] = {
        {"slow", "normal", "fast"}, {"on", "off", "?"}, {"switch", "set", "?"}, {"default", "L is A", "?"}, {"ask", "automatic", "?"},
    };
    std::string ret;
    for (size_t c = 0; c < 5; c++){
        const int value = option_of(word, OPTION_ROWS[c]);
        ret += (c == 0 ? "" : ", ") + std::string(OPTION_ROWS[c].name) + " " + (value < 3 ? NAMES[c][value] : "?");
    }
    return ret;
}


}   //  namespace



FieldMenus::FieldMenus(UsumRng::Console& console, World& world)
    : m_console(console)
    , m_world(world)
{}


//  ---- Small things

void FieldMenus::say(const std::string& text, Say how){
    m_console.log(text, how);
}
void FieldMenus::say_once(const std::string& text){
    if (m_said.insert(text).second){
        m_console.log(text, Say::PLAIN);
    }
}
void FieldMenus::press(const char* button, double wait_ms, int hold_ms){
    UsumRng::Press what;
    what.buttons.emplace_back(button);
    m_console.press(what, hold_ms <= 0 ? HOLD_MS : hold_ms);
    if (wait_ms > 0){
        m_console.wait(wait_ms);
    }
}
void FieldMenus::touch(int x, int y, double wait_ms){
    UsumRng::Press what;
    what.touch_x = x;
    what.touch_y = y;
    m_console.press(what, HOLD_MS);
    if (wait_ms > 0){
        m_console.wait(wait_ms);
    }
}
bool FieldMenus::wait_until(double ms, const std::function<bool()>& done, double pause_ms){
    const double until = m_console.now() + ms;
    //  (That clock stands still while the game does.)
    for (int c = (int)(ms / pause_ms) + 1; c >= 0; c--){
        if (done()){
            return true;
        }
        if (m_console.now() >= until){
            break;
        }
        m_console.wait(pause_ms);
    }
    return false;
}

std::optional<std::vector<uint8_t>> FieldMenus::read_all(uint32_t address, size_t size){
    std::vector<uint8_t> ret;
    while (ret.size() < size){
        const auto bytes = m_world.bytes(address + (uint32_t)ret.size(), std::min(MOST_BYTES, size - ret.size()));
        if (!bytes){
            return std::nullopt;
        }
        ret.insert(ret.end(), bytes->begin(), bytes->end());
    }
    return ret;
}
uint32_t FieldMenus::word(uint32_t address){
    const auto bytes = m_world.bytes(address, 4);
    return bytes ? u32_at(*bytes, 0) : 0;
}
uint32_t FieldMenus::saved_part(uint32_t offset, uint32_t vtable){
    const uint32_t game = word(GAME);
    const uint32_t data = in_heap(game) ? word(game + GAME_DATA) : 0;
    const uint32_t save = in_heap(data) ? word(data + DATA_SAVE) : 0;
    return in_heap(save) && word(save) == CLASS_SAVE && word(save + offset) == vtable ? save + offset : 0;
}
std::vector<uint32_t> FieldMenus::stack(){
    std::vector<uint32_t> ret;
    const uint32_t scenes = word(SCENES);
    const auto bytes = in_heap(scenes) ? m_world.bytes(scenes, 4 * STACK) : std::nullopt;
    for (size_t c = 0; bytes && c < STACK; c++){
        const uint32_t address = u32_at(*bytes, 4 * c);
        if (!in_heap(address)){
            break;
        }
        ret.emplace_back(address);
    }
    return ret;
}

//  "FieldRo+d5fb0", for the log.
std::string FieldMenus::class_text(uint32_t vtable){
    if (vtable < FIRST_MODULE || vtable >= HEAP_START){
        return "main+" + hex(vtable);
    }
    std::string ret = "?+" + hex(vtable);
    uint32_t best = 0;
    uint32_t address = FIRST_MODULE;
    for (size_t c = 0; c < 60 && address >= FIRST_MODULE && address < HEAP_START; c++){
        const auto header = m_world.bytes(address + 0x80, 12);
        if (!header || u32_at(*header, 0) != 0x44584946){
            break;
        }
        if (address <= vtable && address > best){
            best = address;
            std::string name;
            const auto text = m_world.bytes(u32_at(*header, 4), 24);
            for (size_t i = 0; text && i < text->size() && (*text)[i] > 0x20 && (*text)[i] < 0x7f; i++){
                name += (char)(*text)[i];
            }
            ret = name + "+" + hex(vtable - address);
        }
        address = u32_at(*header, 8);
    }
    return ret;
}
std::string FieldMenus::stack_text(){
    std::string ret;
    for (const uint32_t address : stack()){
        ret += (ret.empty() ? "" : ", ") + class_text(word(address));
    }
    return ret.empty() ? "nothing" : ret;
}
std::string FieldMenus::window_text(const Window& window){
    return
        class_text(window.vtable) + " at " + hex(window.address) + ", from +80: " + m_world.numbers_of(window.address + 0x80, 0xe0) +
        ", from +340: " + m_world.numbers_of(window.address + 0x340, 0x28);
}


//  ---- To find a window

bool FieldMenus::is_up(const Window& window){
    const auto bytes = m_world.bytes(window.address, VIEW_SHOWN + 4);
    if (!bytes || u32_at(*bytes, 0) != window.vtable){
        return false;
    }
    return (window.vtable != CLASS_LIST && window.vtable != CLASS_MENU_WINDOW) || (*bytes)[VIEW_SHOWN] != 0;
}
bool FieldMenus::take(uint32_t address, const char* how){
    for (const uint32_t vtable : {CLASS_LIST, CLASS_MENU_WINDOW}){
        const Window window{address, vtable, 0};
        if (!is_up(window)){
            continue;
        }
        m_window = window;
        if (std::find(m_places.begin(), m_places.end(), address) == m_places.end()){
            m_places.insert(m_places.begin(), address);
            m_places.resize(std::min<size_t>(m_places.size(), 6));
        }
        if (*how != 0){
            say_once(std::string("A question is up: ") + class_text(vtable) + ", " + how + ".");
        }
        return true;
    }
    return false;
}

std::optional<uint32_t> FieldMenus::find_below(uint32_t address, const std::vector<uint32_t>& vtables, int steps){
    std::vector<uint32_t> now{address};
    std::set<uint32_t> seen{address};
    int readings = 0;
    for (int step = 0; step <= steps; step++){
        std::vector<uint32_t> next;
        for (const uint32_t at : now){
            if (readings >= 80){
                return std::nullopt;
            }
            readings++;
            const auto bytes = m_world.bytes(at, 0x80);
            if (!bytes){
                continue;
            }
            if (step > 0 && std::find(vtables.begin(), vtables.end(), u32_at(*bytes, 0)) != vtables.end() && (*bytes)[VIEW_SHOWN] != 0){
                return at;
            }
            for (size_t c = 0; c + 4 <= bytes->size(); c += 4){
                const uint32_t pointer = u32_at(*bytes, c);
                if (in_heap(pointer) && seen.insert(pointer).second){
                    next.emplace_back(pointer);
                }
            }
        }
        now = std::move(next);
    }
    return std::nullopt;
}

//  (In pieces, for the 3DS answers nothing else meanwhile.)
std::vector<uint32_t> FieldMenus::search_all(uint32_t vtable, size_t most){
    std::vector<uint32_t> ret;
    const std::vector<uint8_t> what{(uint8_t)vtable, (uint8_t)(vtable >> 8), (uint8_t)(vtable >> 16), (uint8_t)(vtable >> 24)};
    constexpr uint32_t PIECE = 0x400000;
    for (uint32_t at = HEAP_START; at < HEAP_END && ret.size() < most; at += PIECE){
        uint32_t from = at;
        const uint32_t until = std::min(at + PIECE, HEAP_END);
        uint32_t found = 0;
        while (from < until && ret.size() < most && m_console.search(from, until - from, what, found) && found >= from){
            if (found % 4 == 0){
                ret.emplace_back(found);
            }
            from = found + 1;
        }
    }
    return ret;
}

//  "thorough": do not miss one, also when that takes seconds.
bool FieldMenus::find_window(bool thorough){
    if (m_window && is_up(*m_window)){
        return true;
    }
    m_window.reset();
    for (const uint32_t address : std::vector<uint32_t>(m_places)){
        if (take(address, "")){
            return true;
        }
    }
    for (const uint32_t address : stack()){
        if (take(address, "on the stack of the scenes")){
            m_stack_works = true;
            return true;
        }
    }

    //  The longer ways: all of them until one works, and after that now and then.
    m_calls++;
    const bool none = !m_stack_works && !m_manager_works && !m_walk_works;
    const bool all = none || m_calls % (thorough ? 3 : 6) == 0;
    //  Not all the time, for the conversation has to go on too.
    const auto due = [&](const LongWay& way, bool works, double least_ms, double times){
        return (works || all) && ((thorough && (works || none)) || m_console.real_ms() - way.ms > std::max(least_ms, times * way.took_ms));
    };
    const auto timed = [&](LongWay& way, const char* what, const std::function<void()>& run){
        const double started = m_console.real_ms();
        run();
        way.ms = m_console.real_ms();
        way.took_ms = way.ms - started;
        if (!way.said){
            way.said = true;
            say(std::string("To look for a question ") + what + " takes " + number(way.took_ms) + " ms.");
        }
    };

    bool found = false;
    if (due(m_manager_way, m_manager_works, 0, 3)){
        if (!m_world.is_class(m_manager, "FieldRo", FIELD_WINDOWS)){
            m_manager = 0;
            if (m_console.real_ms() - m_manager_search.ms > std::max(20000.0, 8 * m_manager_search.took_ms)){
                timed(m_manager_search, "first a search for the manager of the windows, which", [&]{
                    for (const uint32_t address : search_all(FIRST_MODULE + FIELD_WINDOWS, 3)){
                        if (m_manager == 0 && m_world.is_class(address, "FieldRo", FIELD_WINDOWS)){
                            m_manager = address;
                        }
                    }
                });
                say_once(std::string("The manager of the windows was ") + (m_manager != 0 ? "found." : "not found."));
            }
        }
        if (m_manager != 0){
            timed(m_manager_way, "below the manager of the windows", [&]{
                const std::optional<uint32_t> address = find_below(m_manager, {CLASS_LIST}, 3);
                found = address && take(*address, "below the manager of the windows");
            });
            m_manager_works |= found;
        }
    }
    if (!found && due(m_walk_way, m_walk_works, 0, 4)){
        timed(m_walk_way, "among what the scenes use", [&]{
            const std::optional<uint32_t> address = m_world.find_object("", CLASS_LIST, 2);
            found = address && take(*address, "among what the scenes use");
        });
        m_walk_works |= found;
    }
    if (!found && none && due(m_search_way, false, 8000, 5)){
        timed(m_search_way, "in the whole memory", [&]{
            for (const uint32_t address : search_all(CLASS_LIST, 8)){
                found = found || take(address, "found by a search of the whole memory");
                if (!found){
                    say_once("There is a list that is not shown: " + window_text(Window{address, CLASS_LIST, 0}) + ".");
                }
            }
        });
    }
    return found;
}

//  Something on the stack of the scenes that is not there while the player walks.
bool FieldMenus::find_unknown_window(){
    if (m_usual.empty()){
        return false;
    }
    for (const uint32_t address : stack()){
        const uint32_t vtable = word(address);
        if (vtable != 0 && vtable != CLASS_TEXT && !m_usual.count(vtable) && !m_not_a_question.count(vtable)){
            say_once("Something else is up: " + class_text(vtable) + ".");
            m_window = Window{address, vtable, 0};
            return true;
        }
    }
    return false;
}


//  ---- To see which answer is chosen

FieldMenus::Snapshot FieldMenus::look_at(const Window& window, bool deep){
    const size_t size = window.vtable == CLASS_LIST ? 0x368 : window.vtable == CLASS_MENU_WINDOW ? 0x160 : 0x280;
    Snapshot ret;
    const auto bytes = read_all(window.address, size);
    if (!bytes || u32_at(*bytes, 0) != window.vtable){
        return ret;
    }
    ret.push_back({-1, *bytes});
    for (size_t c = 4; deep && c + 4 <= size && ret.size() < 25; c += 4){
        const uint32_t pointer = u32_at(*bytes, c);
        if (in_heap(pointer) && (pointer < window.address || pointer >= window.address + size) && (c < VIEW_TREE || c >= VIEW_TREE_END)){
            const auto other = m_world.bytes(pointer, 0x100);
            ret.push_back({(int)c, other ? *other : std::vector<uint8_t>()});
        }
    }
    return ret;
}

int FieldMenus::value_at(const Window& window, const Spot& spot){
    const uint32_t base = spot.pointer < 0 ? window.address : word(window.address + (uint32_t)spot.pointer);
    const auto bytes = in_heap(base) ? m_world.bytes(base + (uint32_t)spot.offset, 1) : std::nullopt;
    return bytes ? (*bytes)[0] : -1;
}
//  -1: they do not agree.
int FieldMenus::value_at(const Window& window, const std::vector<Spot>& spots){
    int ret = -1;
    for (const Spot& spot : spots){
        const int value = value_at(window, spot);
        if (value < 0 || value > MOST_ANSWERS || (ret >= 0 && value != ret)){
            return -1;
        }
        ret = value;
    }
    return ret;
}
int FieldMenus::cursor_of(const Window& window){
    const auto layout = m_layouts.find(window.vtable);
    if (layout == m_layouts.end() || layout->second.cursor.empty()){
        return -1;
    }
    for (int c = 0; c < 4; c++){
        const int ret = value_at(window, layout->second.cursor);
        if (ret >= 0){
            return ret;
        }
        //  (It may have moved between two readings.)
        m_console.wait(40);
        if (!is_up(window)){
            return -1;
        }
    }
    say("The places for the chosen answer do not agree any more: it looks for them anew.");
    layout->second.cursor.clear();
    return -1;
}
int FieldMenus::answers_of(const Window& window){
    if (window.vtable == CLASS_MENU_WINDOW){
        const int answers = value_at(window, Spot{-1, (int)MENU_WINDOW_ANSWERS});
        return answers > 0 && answers <= MOST_ANSWERS ? answers : 0;
    }
    const auto layout = m_layouts.find(window.vtable);
    //  (A place that had the right number once can be anything.)
    const int answers = layout != m_layouts.end() && layout->second.seen.size() >= 2 ? value_at(window, layout->second.answers) : 0;
    return answers > 0 ? answers : window.answers;
}
int FieldMenus::count_answers(Window& window){
    if (answers_of(window) == 0){
        (void)learn(window);
    }
    return answers_of(window);
}

bool FieldMenus::learn(Window& window, bool sideways, bool deep, double settle_ms){
    const char* const next = sideways ? "RIGHT" : "DOWN";
    const char* const back = sideways ? "LEFT" : "UP";
    std::vector<Snapshot> looks;
    std::vector<Step> steps;

    struct Best{
        Followed followed;
        std::vector<Spot> spots;
    };
    const auto best_now = [&]{
        Best best;
        for (size_t part = 0; part < looks[0].size(); part++){
            const size_t size = looks[0][part].bytes.size();
            const int pointer = looks[0][part].pointer;
            const bool whole = std::all_of(looks.begin(), looks.end(), [&](const Snapshot& look){
                return part < look.size() && look[part].pointer == pointer && look[part].bytes.size() == size;
            });
            for (size_t c = 4; whole && c < size; c++){
                std::vector<uint8_t> values;
                for (const Snapshot& look : looks){
                    values.emplace_back(look[part].bytes[c]);
                }
                const std::optional<Followed> followed = follow(values, steps);
                if (!followed){
                    continue;
                }
                const int moves = followed->next + followed->back;
                const int most = best.followed.next + best.followed.back;
                if (moves > most){
                    best = Best{*followed, {}};
                }
                //  (With as many moves, what is in the window itself goes first.)
                const bool also = best.spots.empty() || best.spots[0].pointer == pointer;
                if (moves >= most && also && best.spots.size() < 6 && followed->last == best.followed.last && followed->highest == best.followed.highest){
                    best.spots.push_back({pointer, (int)c});
                }
            }
        }
        return best;
    };
    const auto look = [&](Step step){
        looks.emplace_back(look_at(window, deep));
        if (looks.size() > 1){
            steps.emplace_back(step);
        }
        return !looks.back().empty();
    };

    const int pad_ms = settle_ms < 900 ? PAD_MS : HOLD_MS;
    //  What changes by itself is not it.
    for (int c = 0; c < 5; c++){
        if (!look(Step::NOTHING)){
            return false;
        }
        m_console.wait(29 + 13 * c);
    }
    Best best;
    int presses = 0;
    while (presses < MOST_ANSWERS){
        press(next, settle_ms, pad_ms);
        presses++;
        if (!look(Step::NEXT)){
            return false;
        }
        best = best_now();
        if (best.followed.wrapped || (best.followed.next > 0 && best.followed.stays >= 2) || (best.followed.next == 0 && presses >= 3)){
            break;
        }
    }
    m_console.wait(900);
    if (!look(Step::LATE_NEXT)){
        return false;
    }
    //  Where nothing is seen it goes back as often as it went on.
    const int backs = best.followed.next == 0 ? presses : 3;
    int gone_back = 0;
    for (int c = 0; c < backs; c++){
        press(back, settle_ms, pad_ms);
        gone_back++;
        if (!look(Step::BACK)){
            return false;
        }
        best = best_now();
        if (best.followed.next > 0 && best.followed.back > 0){
            break;
        }
    }
    m_console.wait(900);
    if (!look(Step::LATE_BACK)){
        return false;
    }
    best = best_now();

    if (best.followed.next == 0 || best.followed.back == 0){
        //  (Something else changed by chance, and it did not go back all the way.)
        for (; gone_back < presses; gone_back++){
            press(back, settle_ms, pad_ms);
        }
        std::string changed;
        int count = 0;
        for (size_t c = 4; c < looks[0][0].bytes.size() && count < 16; c++){
            const int before = looks[0][0].bytes[c];
            const int after = looks.back()[0].bytes[c];
            if (before != after){
                changed += " +" + hex((uint32_t)c) + ": " + std::to_string(before) + ">" + std::to_string(after);
                count++;
            }
        }
        say(
            std::string("With ") + next + " and " + back + " nothing in the window goes along" + (deep ? ", nor in what it points to" : "") +
            (deep ? ". It is " + window_text(window) : std::string()) + ". Changed meanwhile:" + (changed.empty() ? " nothing" : changed) + "."
        );
        return false;
    }

    Layout& layout = m_layouts[window.vtable];
    layout.sideways = sideways;
    layout.cursor = best.spots;
    std::string values;
    int first = -1;
    const Spot& spot = best.spots[0];
    for (size_t c = 4; c < looks.size(); c++){
        for (const Part& part : looks[c]){
            if (part.pointer == spot.pointer){
                const int value = part.bytes[(size_t)spot.offset];
                values += (values.empty() ? "" : " ") + std::to_string(value);
                first = first < 0 ? value : first;
            }
        }
    }
    const auto text_of = [](const std::vector<Spot>& spots){
        std::string ret;
        for (const Spot& one : spots){
            ret += " ";
            if (one.pointer >= 0){
                ret += "+" + hex((uint32_t)one.pointer) + ">";
            }
            ret += "+" + hex((uint32_t)one.offset);
        }
        return ret.empty() ? std::string(" nowhere") : ret;
    };
    std::string told = class_text(window.vtable) + " keeps the chosen answer at" + text_of(layout.cursor) + " (it went " + values + ").";

    //  How many there are, and where that stands.
    if (best.followed.wrapped || best.followed.stays >= 2){
        const int answers = best.followed.highest + 1;
        window.answers = answers;
        std::vector<Spot> places;
        for (size_t c = 4; c < looks[0][0].bytes.size(); c++){
            if (std::all_of(looks.begin(), looks.end(), [&](const Snapshot& one){ return one[0].bytes[c] == answers; })){
                places.push_back({-1, (int)c});
            }
        }
        if (!layout.seen.empty()){
            std::erase_if(places, [&](const Spot& one){
                return std::find(layout.answers.begin(), layout.answers.end(), one) == layout.answers.end();
            });
        }
        layout.answers = std::move(places);
        layout.seen.insert(answers);
        told += " It has " + std::to_string(answers) + " answers; that number can be at" + text_of(layout.answers) + ".";
    }
    say(told);
    //  Back to where it was.
    (void)move_to(window, first);
    return true;
}
bool FieldMenus::learn(Window& window, bool also_sideways){
    if (m_layouts[window.vtable].failed >= 2){
        return false;
    }
    //  (The second time for a game that is slow, or that keeps it somewhere else.)
    if (learn(window, false, false, 450) || learn(window, false, true, 900)){
        return true;
    }
    if (also_sideways && is_up(window) && (learn(window, true, false, 450) || learn(window, true, true, 900))){
        return true;
    }
    if (is_up(window)){
        m_layouts[window.vtable].failed++;
    }
    return false;
}


//  ---- To answer

bool FieldMenus::move_to(const Window& window, int which){
    const bool sideways = m_layouts[window.vtable].sideways;
    int lost = 0;
    int hold_ms = PAD_MS;
    for (int c = 0; c < 30 && lost < 4; c++){
        const int now = cursor_of(window);
        if (now < 0){
            return false;
        }
        if (now == which){
            //  (Or does a press still work that came late?)
            m_console.wait(150);
            if (cursor_of(window) == which){
                return true;
            }
            continue;
        }
        press(which > now ? (sideways ? "RIGHT" : "DOWN") : (sideways ? "LEFT" : "UP"), 0, hold_ms);
        lost = wait_until(1200, [&]{ return cursor_of(window) != now; }) ? 0 : lost + 1;
        const int then = cursor_of(window);
        hold_ms = lost != 0 ? HOLD_MS : then >= 0 && std::abs(then - now) > 1 ? std::max(hold_ms * 2 / 3, SHORTEST_MS) : hold_ms;
    }
    say("The cursor does not get to answer " + std::to_string(which + 1) + ". It is " + window_text(window) + ".", Say::BAD);
    return false;
}
bool FieldMenus::count_to(const Window& window, int which){
    say("It cannot see which answer is chosen, so it counts from the first one to answer " + std::to_string(which + 1) + ".");
    for (int c = 0; c < which; c++){
        press(m_layouts[window.vtable].sideways ? "RIGHT" : "DOWN", 600);
    }
    return is_up(window);
}
bool FieldMenus::choose(Window window, int which){
    const int before = cursor_of(window);
    const bool seen = before >= 0 || learn(window);
    const int answers = answers_of(window);
    if (answers > 0 && which >= answers){
        say("There is no answer " + std::to_string(which + 1) + ": there are " + std::to_string(answers) + ".", Say::BAD);
        return false;
    }
    if (!is_up(window)){
        m_window.reset();
        say("The question went away before it was answered.", Say::BAD);
        return false;
    }
    if (!(seen ? move_to(window, which) : count_to(window, which))){
        return false;
    }
    for (int c = 0; c < 4; c++){
        press("A", 0);
        const bool gone = wait_until(2500, [&]{
            if (!is_up(window)){
                return true;
            }
            //  Another question at the same place.
            const int now = seen ? cursor_of(window) : -1;
            return now >= 0 && now != which;
        });
        if (gone){
            m_window.reset();
            say(
                "Answer " + std::to_string(which + 1) + (answers > 0 ? " of " + std::to_string(answers) : "") + " chosen" +
                (seen ? "." : ", without seeing it.")
            );
            return true;
        }
    }
    say("The question does not go away with A. It is " + window_text(window) + ".", Say::BAD);
    return false;
}

std::optional<FieldMenus::Question> FieldMenus::question(){
    const Moment now = m_world.look();
    if (now.doing == Doing::WALKING){
        remember_usual();
    }
    //  (The menu of X has windows with answers too, but they are not questions.)
    if (
        now.doing == Doing::WALKING || now.doing == Doing::LOADING || now.doing == Doing::BATTLE ||
        (now.doing == Doing::MENU && now.scene == "FieldRo") || !find_window()
    ){
        return std::nullopt;
    }
    Question ret;
    ret.answers = count_answers(*m_window);
    ret.cursor = cursor_of(*m_window);
    return ret;
}
bool FieldMenus::answer(int which){
    if (which < 0 || !find_window()){
        say("There is no question to answer.", Say::BAD);
        return false;
    }
    return choose(*m_window, which);
}

void FieldMenus::remember_usual(){
    if (!m_usual.empty()){
        return;
    }
    for (const uint32_t address : stack()){
        m_usual.insert(word(address));
    }
}


//  ---- The first Pokemon

bool FieldMenus::has_a_pokemon(){
    const auto bytes = m_world.bytes(UsumRng::Address::PARTY, UsumRng::POKEMON_BYTES);
    return bytes && UsumRng::unscramble(*bytes);
}
int FieldMenus::starter_counter(){
    const uint32_t story = saved_part(SAVE_STORY, CLASS_STORY);
    const auto bytes = story != 0 ? m_world.bytes(story + 4 + 2 * WORK_STARTER, 2) : std::nullopt;
    return bytes ? (*bytes)[0] | (*bytes)[1] << 8 : -1;
}
std::optional<int> FieldMenus::starter_chosen(){
    for (uint32_t c = 0; c < 6; c++){
        const auto bytes = m_world.bytes(UsumRng::Address::PARTY + c * UsumRng::Address::PARTY_NEXT, UsumRng::POKEMON_BYTES);
        const std::optional<UsumRng::SeenPokemon> seen = bytes ? UsumRng::unscramble(*bytes) : std::nullopt;
        if (!seen){
            break;
        }
        //  (Each has two more after it that it grows into.)
        if (seen->species >= 722 && seen->species <= 730){
            return (seen->species - 722) / 3;
        }
    }
    const int counter = starter_counter();
    return counter == 1 || counter == 2 ? std::optional<int>(counter) : std::nullopt;
}

std::vector<int> FieldMenus::starters_named(uint32_t address, int steps, int& texts){
    struct Node{
        uint32_t address;
        //  The places of the pointers that lead to it.
        std::vector<size_t> path;
    };
    std::vector<Node> now{{address, {}}};
    std::set<uint32_t> seen{address};
    std::map<std::vector<size_t>, int> names;
    int readings = 0;
    for (int step = 0; step <= steps; step++){
        std::vector<Node> next;
        for (const Node& node : now){
            const auto bytes = readings < 160 ? read_all(node.address, step == 0 ? 0x368 : 0x80) : std::nullopt;
            readings++;
            if (!bytes){
                continue;
            }
            if (step > 0 && u32_at(*bytes, 0) == CLASS_STRING){
                const uint32_t buffer = u32_at(*bytes, 4);
                const size_t length = u32_at(*bytes, 8) >> 16;
                const auto letters = in_heap(buffer) && length > 0 && length <= 256 ? m_world.bytes(buffer, 2 * length) : std::nullopt;
                readings++;
                if (!letters){
                    continue;
                }
                texts++;
                std::u16string text;
                for (size_t c = 0; c < length; c++){
                    text += (char16_t)((*letters)[2 * c] | (*letters)[2 * c + 1] << 8);
                }
                for (const StarterName& name : STARTER_NAMES){
                    const size_t at = text.find(name.name);
                    if (at != std::u16string::npos){
                        std::vector<size_t> path = node.path;
                        path.emplace_back(at);
                        names.emplace(std::move(path), name.starter);
                    }
                }
                continue;
            }
            for (size_t c = 4; c + 4 <= bytes->size(); c += 4){
                const uint32_t pointer = u32_at(*bytes, c);
                if ((step == 0 && c >= VIEW_TREE && c < VIEW_TREE_END) || !in_heap(pointer) || !seen.insert(pointer).second){
                    continue;
                }
                std::vector<size_t> path = node.path;
                path.emplace_back(c);
                next.push_back({pointer, std::move(path)});
            }
        }
        now = std::move(next);
    }
    std::vector<int> ret;
    for (const auto& one : names){
        if (std::find(ret.begin(), ret.end(), one.second) == ret.end()){
            ret.emplace_back(one.second);
        }
    }
    return ret;
}

//  Of whom the text speaks that is on the screen. -1: of none that can be seen, or of more.
int FieldMenus::starter_in_the_text(){
    std::vector<uint32_t> windows;
    for (const uint32_t address : stack()){
        if (word(address) == CLASS_TEXT){
            windows.emplace_back(address);
        }
    }
    if (windows.empty()){
        if (const std::optional<uint32_t> found = m_world.find_object("", CLASS_TEXT, 2)){
            windows.emplace_back(*found);
        }
    }
    if (windows.empty()){
        windows = search_all(CLASS_TEXT, 4);
    }
    std::set<int> names;
    int texts = 0;
    for (const uint32_t address : windows){
        if (is_up(Window{address, CLASS_TEXT, 0}) && (word(address + VIEW_SHOWN) & 0xff) != 0){
            for (const int name : starters_named(address, 2, texts)){
                names.insert(name);
            }
        }
    }
    std::string told;
    for (const int name : names){
        told += std::string(" ") + STARTERS[name];
    }
    say_once(
        "Windows with text: " + std::to_string(windows.size()) + ", texts that can be read: " + std::to_string(texts) +
        ", first Pokemon in them:" + (told.empty() ? " none" : told) + "."
    );
    return names.size() == 1 ? *names.begin() : -1;
}

//  How many answers the window has that is up now. 0: that cannot be seen, or it is
//  something else (then m_window is empty).
int FieldMenus::answers_of_choice(){
    Window& window = *m_window;
    int ret = count_answers(window);
    if (ret == 0){
        int texts = 0;
        ret = starters_named(window.address, 3, texts).size() == 3 ? 3 : 0;
    }
    if (window.vtable != CLASS_LIST && window.vtable != CLASS_MENU_WINDOW && ret != 2 && ret != 3){
        m_not_a_question.insert(window.vtable);
        m_window.reset();
        return 0;
    }
    return ret;
}

bool FieldMenus::starter_choice_is_up(){
    const Moment now = m_world.look();
    if (now.doing == Doing::WALKING){
        remember_usual();
    }
    //  It is on Route 1.
    if (now.doing != Doing::EVENT || now.zone > 5 || has_a_pokemon() || (!find_window(true) && !find_unknown_window())){
        return false;
    }
    const int answers = answers_of_choice();
    if (!m_window || answers == 3){
        return answers == 3;
    }
    if (answers == 1 || answers > 3){
        return false;
    }
    //  Is it already the question whether it shall be that one? When that cannot be seen
    //  choose_starter() says No, which is right for both: but not for ever.
    return answers == 0 || starter_in_the_text() >= 0 || m_unclear++ < 2;
}

//  The choice has three answers, and after it comes a question with two: whether it shall
//  be that one. Both can be up when this begins, and after a No the choice comes again.
bool FieldMenus::choose_starter(int which){
    if (which < 0 || which > 2){
        return false;
    }
    //  Which one each answer is. The script of the game has them in this order.
    std::array<int, 3> order{0, 1, 2};
    const int counter_before = starter_counter();
    bool order_known = false;
    bool believe_names = true;
    bool seen = true;
    int target = -1;        //  the answer that was chosen last
    int wrong_before = -1;
    int choices = 0;
    int noes = 0;
    int on = 0;
    double quiet = m_console.now();
    bool yes = false;
    while (!yes){
        if (choices + noes > 0 && has_a_pokemon()){
            break;
        }
        const Moment now = m_world.look();
        if (now.doing != Doing::EVENT || (!find_window(true) && !find_unknown_window())){
            const bool begun = choices + noes > 0;
            if (begun ? on >= 24 : m_console.now() - quiet > 8000){
                say(
                    std::string(begun ? "The question whether it shall be that one does not come" : "The choice of the first Pokemon is not up") +
                    ". The game is now: " + doing_name(now.doing) + ", " + now.scene + ". On the stack: " + stack_text() + ".",
                    Say::BAD
                );
                return false;
            }
            if (begun && m_console.now() - quiet > 2500){
                //  The conversation goes on with B too, and B never says Yes.
                if (now.doing == Doing::EVENT){
                    press("B", 300);
                }
                on++;
                quiet = m_console.now();
            }
            m_console.wait(150);
            continue;
        }
        const int answers = answers_of_choice();
        quiet = m_console.now();
        if (!m_window){
            continue;
        }
        on = 0;
        const Window window = *m_window;
        //  (The choice comes again after a No, and then the last text can still be there.)
        const bool again = answers == 0 && target < 0 && choices + noes > 0;
        const int shown = answers == 3 || again || !believe_names ? -1 : starter_in_the_text();

        if (answers == 3 || again || (answers == 0 && shown < 0 && target < 0)){
            if (++choices > 6){
                say("It did not get to the right one.", Say::BAD);
                return false;
            }
            if (!order_known){
                order_known = true;
                int texts = 0;
                const std::vector<int> names = starters_named(window.address, 3, texts);
                if (names.size() == 3){
                    std::copy(names.begin(), names.end(), order.begin());
                    say(std::string("The answers are ") + STARTERS[order[0]] + ", " + STARTERS[order[1]] + " and " + STARTERS[order[2]] + ".");
                }else{
                    say(
                        "The names of the answers cannot be read (" + std::to_string(texts) +
                        " texts): it takes them as Rowlet, Litten, Popplio, from the first one."
                    );
                }
            }
            target = (int)(std::find(order.begin(), order.end(), which) - order.begin());
            seen = cursor_of(window) >= 0;
            if (!choose(window, target)){
                return false;
            }
            continue;
        }
        if (answers != 2 && answers != 0){
            say("This is another question: it has " + std::to_string(answers) + " answers.", Say::BAD);
            return false;
        }

        //  Whether it shall be that one. The counter of the story can say it too.
        const int counter = starter_counter();
        const int is = shown >= 0 ? shown : counter >= 0 && counter <= 2 && (counter != counter_before || counter > 0) ? counter : -1;
        if (is == which){
            say(std::string("The game asks about ") + STARTERS[which] + ": Yes.");
        }else if (is >= 0){
            say(std::string("The game asks about ") + STARTERS[is] + ", not about " + STARTERS[which] + ": No.");
        }else if (target >= 0 && seen && answers == 2){
            say(std::string("The name in the question cannot be read. By the cursor it is ") + STARTERS[which] + ": Yes.");
        }else if (target >= 0){
            //  (B is No, also when the cursor cannot be seen.)
            say("It sees neither the cursor nor the name of the Pokemon, so it does not say Yes.", Say::BAD);
            for (int c = 0; c < 3 && is_up(window); c++){
                press("B", 0);
                (void)wait_until(2500, [&]{ return !is_up(window); });
            }
            m_window.reset();
            return false;
        }else{
            say("It is not clear what this question is about: No.");
        }
        yes = is == which || (is < 0 && target >= 0);
        if (!yes && ++noes > 6){
            return false;
        }
        if (!choose(window, yes ? 0 : 1)){
            return false;
        }
        if (is >= 0 && !yes && target >= 0){
            if (is == wrong_before){
                //  Another answer, and the same name: that is not the name in the question.
                say("It is the same name again, so that is an old text. It goes by the order now.");
                believe_names = false;
                order = {0, 1, 2};
            }else{
                wrong_before = is;
                std::swap(order[(size_t)target], *std::find(order.begin(), order.end(), is));
            }
        }
        if (!yes){
            target = -1;
        }
    }

    //  What does the game say?
    std::optional<int> chosen;
    (void)wait_until(2500, [&]{
        chosen = has_a_pokemon() ? starter_chosen() : std::nullopt;
        return chosen || starter_counter() != counter_before;
    }, 200);
    const int counter = starter_counter();
    if (!chosen && counter != counter_before && counter >= 0 && counter <= 2){
        chosen = counter;
    }
    if (chosen && *chosen != which){
        say(std::string("The game gave ") + STARTERS[*chosen] + ", not " + STARTERS[which] + ".", Say::BAD);
        return false;
    }
    say(
        std::string(STARTERS[which]) + " was chosen" + (seen ? "" : ", counted from the first answer") +
        (chosen ? ", and the memory says so." : ". (The memory does not say it yet.)"),
        Say::GOOD
    );
    return true;
}


//  ---- The menu

bool FieldMenus::start_from_the_field(){
    const bool ready = wait_until(4000, [&]{
        const Doing doing = m_world.look().doing;
        return doing == Doing::WALKING || doing == Doing::MENU;
    }, 200);
    const Moment now = m_world.look();
    if (ready && now.doing == Doing::MENU){
        return leave_menus();
    }
    if (now.doing != Doing::WALKING){
        say(std::string("The player does not walk now (") + doing_name(now.doing) + ", " + now.scene + "), so the menu cannot be opened.", Say::BAD);
        return false;
    }
    remember_usual();
    return true;
}
bool FieldMenus::leave_menus(){
    int walking = 0;
    int others = 0;
    for (int c = 0; c < 60; c++){
        const Moment now = m_world.look();
        if (now.doing == Doing::WALKING){
            if (++walking >= 2){
                return true;
            }
            m_console.wait(250);
            continue;
        }
        walking = 0;
        if (now.doing == Doing::MENU || now.doing == Doing::UNKNOWN){
            //  (B also says No to the questions of the menus.)
            press("B", 700);
            if (c >= 20){
                break;
            }
        }else{
            if (++others >= 30){
                break;
            }
            m_console.wait(300);
        }
    }
    const Moment now = m_world.look();
    say(
        std::string("The player does not get back to the world: ") + doing_name(now.doing) + ", " + now.scene + ". On the stack: " + stack_text() + ".",
        Say::BAD
    );
    return false;
}
bool FieldMenus::open_menu(){
    for (int c = 0; c < 4; c++){
        const Moment now = m_world.look();
        if (now.doing == Doing::MENU && now.scene == "FieldRo"){
            return true;
        }
        if (now.doing != Doing::WALKING){
            m_console.wait(700);
            continue;
        }
        press("X", 0);
        if (wait_until(1800, [&]{ return m_world.look().doing == Doing::MENU; }, 100)){
            m_console.wait(500);
            return true;
        }
    }
    say("X does not open the menu. On the stack: " + stack_text() + ".", Say::BAD);
    return false;
}

bool FieldMenus::open_entry(int entry, const char* scene){
    bool turned = false;
    for (int c = 0; c < 6; c++){
        //  (The player can move the entries, and the game does when a new one comes.)
        const uint32_t menu = saved_part(SAVE_MENU, CLASS_MENU);
        const auto bytes = menu != 0 ? m_world.bytes(menu, 0x34) : std::nullopt;
        if (!bytes){
            say("The order of the menu cannot be read.", Say::BAD);
            return false;
        }
        const uint32_t word_now = u32_at(*bytes, 0x30);
        std::string table;
        int place = -1;
        for (int i = 0; i < 12; i++){
            const int id = (*bytes)[0x0c + (size_t)i];
            const bool open = id < 12 && (word_now >> (15 + id) & 1) != 0;
            table += i == 0 ? "" : " ";
            table += open ? std::to_string(id) : "-";
            if (open && id == entry){
                place = i;
            }
        }
        say_once("The entries of the menu: " + table + " (the word after them: " + hex(word_now & 7) + ").");
        if (place < 0){
            say("That entry is not in the menu yet.", Say::BAD);
            return false;
        }
        //  Bits 1 and 2: the pages that there are. Bit 0 is most likely the page that is open.
        const int page = place / 6;
        const bool two_pages = (word_now >> 1 & 3) == 3 || page == 1;
        turned = c == 0 ? (int)(word_now & 1) != page : !turned;
        if (two_pages && turned){
            touch(page == 0 ? 16 : 303, 12, 700);
        }
        const int slot = place % 6;
        touch(SLOT_X[slot % 2], SLOT_Y[slot / 2], 0);
        std::string now;
        wait_until(3500, [&]{
            now = m_world.look().scene;
            return !now.empty() && now != "FieldRo";
        }, 120);
        if (now == scene){
            return true;
        }
        if (!now.empty() && now != "FieldRo"){
            say("Another part of the menu opened: " + now + ".");
            for (int i = 0; i < 8 && m_world.look().scene != "FieldRo"; i++){
                press("B", 900);
            }
            m_console.wait(500);
        }
        if (!open_menu()){
            return false;
        }
    }
    say(std::string(scene) + " does not open. On the stack: " + stack_text() + ".", Say::BAD);
    return false;
}


//  ---- The options

std::optional<uint32_t> FieldMenus::options_word(){
    const uint32_t part = saved_part(SAVE_OPTIONS, CLASS_OPTIONS);
    const auto bytes = part != 0 ? m_world.bytes(part + 4, 4) : std::nullopt;
    return bytes ? std::optional<uint32_t>(u32_at(*bytes, 0)) : std::nullopt;
}
std::optional<GameOptions> FieldMenus::options(){
    const std::optional<uint32_t> now = options_word();
    if (!now || option_of(*now, OPTION_ROWS[0]) > 2 || option_of(*now, OPTION_ROWS[3]) > 1){
        return std::nullopt;
    }
    GameOptions ret;
    ret.text_speed = option_of(*now, OPTION_ROWS[0]);
    ret.battle_effects = option_of(*now, OPTION_ROWS[1]) == 0;
    ret.battle_style_set = option_of(*now, OPTION_ROWS[2]) == 1;
    ret.l_is_a = option_of(*now, OPTION_ROWS[3]) == 1;
    return ret;
}

//  On the screen of the options. The rows go around; the values stop at both ends.
void FieldMenus::change_options(uint32_t now, uint32_t wanted, int pad_ms){
    Window window;
    window.address = m_world.find_object("Config", CONFIG_FRAME, 2).value_or(0);
    window.vtable = window.address != 0 ? word(window.address) : 0;
    if (window.address == 0){
        say_once("The list of the options was not found, so it counts the rows. On the stack: " + stack_text() + ".");
    }
    //  (Not sideways: that changes the options.)
    const bool seen = window.address != 0 && (cursor_of(window) >= 0 || learn(window, false));
    int at = 0;
    for (int row = 0; row < 5; row++){
        const OptionRow& option = OPTION_ROWS[row];
        const int from = option_of(now, option);
        const int to = option_of(wanted, option);
        if (from == to){
            continue;
        }
        if (seen){
            if (!move_to(window, row)){
                return;
            }
        }else{
            for (; at < row; at++){
                press("DOWN", 350, pad_ms);
            }
        }
        //  To an end it can press too often.
        const bool end = to == 0 || to == option.values - 1;
        const int presses = std::min(std::abs(to - from), option.values) + (end ? 1 : 0);
        for (int c = 0; c < presses; c++){
            press(to < from ? "LEFT" : "RIGHT", 350, pad_ms);
        }
    }
}

bool FieldMenus::set_options(const GameOptions& wish){
    const std::optional<uint32_t> before = options_word();
    if (!before || !options()){
        say("The options cannot be read" + (before ? " (" + hex(*before) + ")" : std::string()) + ", so it leaves them as they are.", Say::BAD);
        return false;
    }
    const int values[4] = {std::clamp(wish.text_speed, 0, 2), wish.battle_effects ? 0 : 1, wish.battle_style_set ? 1 : 0, wish.l_is_a ? 1 : 0};
    uint32_t wanted = *before;
    for (size_t c = 0; c < 4; c++){
        wanted = with_option(wanted, OPTION_ROWS[c], values[c]);
    }
    if (wanted == *before){
        say("The options are as they should be: " + options_text(*before) + ".");
        return true;
    }
    if (!start_from_the_field()){
        return false;
    }
    say("The options are: " + options_text(*before) + ". They become: " + options_text(wanted) + ".", Say::STEP);

    uint32_t now = *before;
    for (int c = 0; c < 4 && now != wanted; c++){
        if (!open_menu() || !open_entry(ENTRY_OPTIONS, "Config")){
            break;
        }
        m_console.wait(900);
        change_options(now, wanted, c % 2 == 0 ? HOLD_MS : PAD_MS);
        //  A keeps them, and goes back to the menu.
        bool closed = false;
        for (int i = 0; i < 4 && !closed; i++){
            press("A", 0);
            closed = wait_until(3000, [&]{ return m_world.look().scene != "Config"; }, 120);
        }
        if (!closed){
            say("The screen of the options does not close with A. On the stack: " + stack_text() + ".", Say::BAD);
            break;
        }
        (void)wait_until(3000, [&]{ return m_world.look().scene == "FieldRo"; }, 120);
        m_console.wait(500);
        const uint32_t after = options_word().value_or(now);
        say("The options are now: " + options_text(after) + " (" + hex(now) + " > " + hex(after) + ").");
        now = after;
    }
    const bool left = leave_menus();
    now = options_word().value_or(now);
    std::string missing;
    for (const OptionRow& row : OPTION_ROWS){
        if (option_of(now, row) != option_of(wanted, row)){
            missing += (missing.empty() ? "" : ", ") + std::string(row.name);
        }
    }
    if (!missing.empty()){
        say("Not as it should be: " + missing + ".", Say::BAD);
        return false;
    }
    say("The options are set.", Say::GOOD);
    return left;
}


//  ---- To save

bool FieldMenus::find_report(){
    if (m_report != 0 && m_world.is_class(m_report, "FieldMenu", REPORT)){
        return true;
    }
    m_report = 0;
    for (const uint32_t address : stack()){
        if (m_world.is_class(address, "FieldMenu", REPORT)){
            m_report = address;
        }else if (m_world.is_class(address, "FieldMenu", REPORT_OWNER)){
            const uint32_t owned = word(address + OWNER_REPORT);
            m_report = m_world.is_class(owned, "FieldMenu", REPORT) ? owned : m_report;
        }
    }
    if (m_report == 0){
        m_report = m_world.find_object("FieldMenu", REPORT, 2).value_or(0);
    }
    return m_report != 0;
}
std::optional<FieldMenus::Report> FieldMenus::report(){
    if (!m_world.is_class(m_report, "FieldMenu", REPORT)){
        return std::nullopt;
    }
    const auto bytes = m_world.bytes(m_report + REPORT_ANSWER, 2);
    return bytes ? std::optional<Report>(Report{(*bytes)[0], (*bytes)[1]}) : std::nullopt;
}

//  The states of the question: 3 waits for the answer, 4 and 5 write, 6 and 7 say that it
//  went well, 8 and 9 that it did not, 10 is over. The answer: 255 none, 0 Yes, 1 No.
bool FieldMenus::save(){
    if (!start_from_the_field()){
        return false;
    }
    //  (A part of the game may have been loaded since the last look.)
    (void)m_world.has_module("FieldMenu");
    const auto asks = [&]{
        const std::optional<Report> now = find_report() ? report() : std::nullopt;
        return now && now->state == 3 && now->answer == 255;
    };
    bool good = false;
    bool bad = false;
    bool wrote = false;
    for (int round = 0; round < 3 && !good && !bad && !wrote; round++){
        m_report = 0;
        bool asked = false;
        for (int c = 0; c < 4 && !asked; c++){
            if (!open_menu()){
                break;
            }
            press("Y", 0);
            asked = wait_until(2500, asks, 120);
        }
        if (!asked){
            say("The question whether to save did not come. On the stack: " + stack_text() + ".", Say::BAD);
            break;
        }
        m_console.wait(300);
        //  The cursor is on Yes.
        press("A", 0);
        double pressed = m_console.now();
        int presses = 1;
        std::string states = "3";
        int state = 3;
        const bool over = wait_until(90000, [&]{
            const std::optional<Report> now = report();
            if (!now){
                return true;
            }
            if (now->state != state){
                state = now->state;
                states += " " + std::to_string(state);
            }
            good |= state == 6 || state == 7 || (state == 10 && wrote);
            bad |= state == 8 || state == 9;
            wrote |= state == 4 || state == 5;
            if (state == 3 && now->answer == 255 && m_console.now() - pressed > 1500){
                if (presses >= 5){
                    return true;
                }
                press("A", 0);
                pressed = m_console.now();
                presses++;
            }
            return state == 10 || bad || (state == 3 && now->answer == 1);
        }, 50);
        say("Saving went through: " + states + (over ? "." : ", and did not end."));
        if (!over){
            break;
        }
    }
    if (bad || !good){
        say(
            bad ? "The game says that it could not save." : wrote ? "It is not clear whether the game saved." : "The game did not save.", Say::BAD
        );
    }
    //  Mostly the game goes back to the world by itself.
    (void)wait_until(3000, [&]{ return m_world.look().doing != Doing::MENU; }, 150);
    (void)leave_menus();
    good &= !bad;
    if (good){
        say("The game is saved.", Say::GOOD);
    }
    return good;
}


}
}
}
