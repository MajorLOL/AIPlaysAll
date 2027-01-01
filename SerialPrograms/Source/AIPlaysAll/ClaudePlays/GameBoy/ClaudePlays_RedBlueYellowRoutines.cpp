/*  AIPlaysAll AI Plays: Pokemon Red, Blue and Yellow, the tools that press
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Each of them presses, waits until it is done on the emulator, and looks into
 *  the memory before it goes on. Whatever comes between (a battle, a text, a
 *  question) ends the tool with a word about it.
 *
 */

#include <algorithm>
#include <cstdlib>
#include <deque>
#include <map>
#include <set>
#include <utility>
#include "ClaudePlays_RedBlueYellow.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{
namespace RedBlueYellow{

using std::to_string;


namespace{

const int MOVE_CUT = 15;
const int MOVE_FLY = 19;
const int MOVE_SURF = 57;
const int MOVE_STRENGTH = 70;
const int MOVE_DIG = 91;
const int MOVE_TELEPORT = 100;
const int MOVE_FLASH = 148;

const Step STEPS[4] = {Step::UP, Step::DOWN, Step::LEFT, Step::RIGHT};

std::string place_words(Tile place){
    return "(" + to_string(place.x) + ", " + to_string(place.y) + ")";
}
bool holds(const std::string& text, const std::string& part){
    return text.find(part) != std::string::npos;
}

}


Routines::Routines(Memory& memory, World& world, PlayConsole& console)
    : m_memory(memory)
    , m_world(world)
    , m_pad(console)
{
    m_memory.fresh();
}


//
//  The pad and the clock
//

void Routines::press(const std::string& button, int frames, int after){
    m_pad.press(button, frames, after);
    m_memory.fresh();
}
void Routines::wait(int frames){
    m_pad.wait(frames);
    m_memory.fresh();
}
bool Routines::wait_until(const std::function<bool()>& is_so, int frames, int every){
    const int until = m_pad.frames() + frames;
    while (!is_so()){
        if (m_pad.frames() >= until){
            return false;
        }
        wait(every);
    }
    return true;
}


//
//  Texts and menus
//

void Routines::note_page(const Screen& screen){
    if (!screen.has_text_box()){
        m_page_new = true;
        return;
    }
    const std::array<std::string, 2> now = screen.box_lines();
    if (now[0].empty() && now[1].empty()){
        m_page_new = true;
        return;
    }
    const auto begins = [](const std::string& line, const std::string& with){
        return line.compare(0, with.size(), with) == 0;
    };
    if (!m_page_new && begins(now[0], m_page[0]) && begins(now[1], m_page[1])){
        m_page = now;           //  It is being written.
        return;
    }
    if (!m_page_new && !m_page[1].empty() && begins(m_page[1], now[0]) && now[0].size() == m_page[1].size()){
        //  The second line has moved up.
        m_said += (m_said.empty() ? "" : " ") + m_page[0];
        m_page = now;
        return;
    }
    end_page();
    m_page = now;
    m_page_new = false;
}
void Routines::end_page(){
    for (std::string& line : m_page){
        if (!line.empty()){
            m_said += (m_said.empty() ? "" : " ") + line;
            line.clear();
        }
    }
    m_page_new = true;
}
std::string Routines::take_said(){
    end_page();
    std::string ret;
    ret.swap(m_said);
    return ret;
}

Routines::Now Routines::read_on(int frames){
    const int until = m_pad.frames() + frames;
    const bool in_battle = m_memory.battle() != 0;
    Screen before;
    int still = 0;
    int free_for = 0;
    while (m_pad.frames() < until){
        if (!in_battle && m_memory.battle() != 0){
            end_page();
            return Now::BATTLE;
        }
        if (m_memory.in_game() && m_memory.free_to_walk()){
            //  (Between two texts of a scene it may look so for a moment.)
            free_for++;
            if (free_for >= 3){
                end_page();
                return Now::FREE;
            }
            wait(4);
            continue;
        }
        free_for = 0;

        const Screen now = m_memory.screen();
        const Menu menu = m_memory.menu();
        const bool same = now.tiles == before.tiles;
        before = now;
        note_page(now);
        if (menu.kind != Menu::Kind::NONE){
            still = same ? still + 4 : 0;
            //  A list that was answered may stay on the screen with its cursor
            //  while the text goes on (the fossils of Cinnabar): then the arrow of
            //  the text only blinks.
            const bool answered = menu.kind == Menu::Kind::PLAIN && menu.entries == m_answered && now.has_text_box();
            if (still >= (answered ? 60 : 8)){
                const bool fights = menu.kind == Menu::Kind::BATTLE || menu.kind == Menu::Kind::SAFARI;
                return fights ? Now::BATTLE : Now::MENU;
            }
            wait(4);
            continue;
        }
        still = same ? still + 4 : 0;
        if (now.waits_for_button()){
            press("B");
            still = 0;
            continue;
        }
        if (now.has_text_box()){
            //  B would stop an evolution.
            const bool evolves = holds(short_form(m_page[0] + m_page[1]), "evolving");
            if (!evolves && still >= (m_memory.battle() != 0 ? 90 : 28)){
                press("B");
                still = 0;
                continue;
            }
        }else if (still >= 120){
            //  A page of the Pokedex, a picture: any button.
            press("B");
            still = 0;
            continue;
        }
        wait(4);
    }
    return Now::BUSY;
}

bool Routines::press_and_see(const std::string& button){
    const Screen before = m_memory.screen();
    const uint8_t window = m_memory.read8(m_memory.at().hWY);
    press(button, 4, 8);
    //  A vending machine rumbles for two seconds before anything is written.
    return wait_until([&]{
        return m_memory.screen().tiles != before.tiles || m_memory.read8(m_memory.at().hWY) != window;
    }, button == "A" ? 150 : 60);
}

bool Routines::move_cursor(int entry){
    int without_effect = 0;
    for (int c = 0; c < 130 && without_effect < 5; c++){
        const Menu menu = m_memory.menu();
        if (menu.kind == Menu::Kind::NONE || entry < 0 || (menu.kind != Menu::Kind::QUANTITY && entry >= (int)menu.entries.size())){
            //  It may be drawn anew.
            without_effect++;
            wait(6);
            continue;
        }
        if (menu.current == entry){
            return true;
        }
        std::string button = menu.current < entry ? "DOWN" : "UP";
        if (menu.kind == Menu::Kind::BATTLE || menu.kind == Menu::Kind::SAFARI){
            //  Two columns of two.
            if (menu.current / 2 != entry / 2){
                button = entry / 2 == 1 ? "RIGHT" : "LEFT";
            }
        }
        press(button, 3, 7);
        const int now = m_memory.menu().current;
        without_effect = now == menu.current ? without_effect + 1 : 0;
    }
    return false;
}
bool Routines::pick(int entry){
    if (!move_cursor(entry)){
        return false;
    }
    m_answered = m_memory.menu().entries;
    return press_and_see("A");
}
bool Routines::pick(const std::string& word){
    const int entry = m_memory.menu().find(word);
    return entry >= 0 && pick(entry);
}

bool Routines::close_menus(){
    for (int c = 0; c < 25; c++){
        const Now now = read_on(600);
        if (now == Now::FREE){
            return true;
        }
        if (now == Now::BATTLE){
            return false;
        }
        if (now == Now::MENU){
            press("B", 4, 14);
        }
    }
    return false;
}
bool Routines::open_start_menu(const std::string& entry){
    if (!m_memory.in_game()){
        for (int c = 0; c < 12; c++){
            press("START", 4, 40);
            if (m_memory.menu().kind != Menu::Kind::NONE){
                return entry.empty() || pick(entry);
            }
        }
        return false;
    }
    if (!m_memory.free_to_walk() && !close_menus()){
        return false;
    }
    for (int c = 0; c < 3; c++){
        press("START", 5, 10);
        if (wait_until([&]{ return m_memory.menu().kind == Menu::Kind::PLAIN; }, 40)){
            return entry.empty() || pick(entry);
        }
    }
    return false;
}

PlayResult Routines::finish(const std::string& text, bool is_error){
    std::string ret = take_said();
    if (ret.size() > 1500){
        ret = "..." + ret.substr(ret.size() - 1500);
    }
    if (!ret.empty()){
        ret = "The game said: \"" + ret + "\"";
    }
    if (!text.empty()){
        ret += (ret.empty() ? "" : "\n") + text;
    }
    m_memory.fresh();
    const Menu menu = m_memory.menu();
    if (menu.kind != Menu::Kind::NONE && menu.kind != Menu::Kind::BATTLE && menu.kind != Menu::Kind::SAFARI){
        ret += std::string(ret.empty() ? "" : "\n") + "Now a choice waits: " + menu.in_words() + ". Answer with choose.";
    }
    return is_error ? tool_error(ret) : tool_result(ret);
}


//
//  Walking
//

void Routines::look(){
    m_memory.fresh();
    m_world.update();
}
Abilities Routines::abilities(){
    Abilities ret;
    const uint8_t badges = m_memory.badges();
    for (const Member& member : m_memory.team()){
        ret.cut = ret.cut || ((badges & 0x02) != 0 && member.knows(MOVE_CUT));
        ret.surf = ret.surf || ((badges & 0x10) != 0 && member.knows(MOVE_SURF));
    }
    ret.card_key = m_memory.count_of(Items::CARD_KEY) > 0;
    ret.bicycle = m_memory.count_of(Items::BICYCLE) > 0;
    ret.saffron =
        (m_memory.read8(m_memory.at().wStatusFlags1) & 0x40) != 0 ||
        m_memory.count_of(Items::FRESH_WATER) > 0 || m_memory.count_of(Items::SODA_POP) > 0 || m_memory.count_of(Items::LEMONADE) > 0;
    return ret;
}
void Routines::set_wild(const ToolInput& input){
    const std::string word = input.word("wild");
    m_wild = word == "fight" ? Wild::FIGHT : word == "run" ? Wild::RUN : Wild::STOP;
}

void Routines::hold_steps(Step step, int count){
    //  A step lasts 16 frames (8 on the bicycle). The button is let go in the
    //  middle of the last one: a game that is slow then takes fewer steps,
    //  never more.
    const int each = m_memory.biking() ? 8 : 16;
    m_pad.play({
        PadStep{{step_button(step)}, 2 + each * (count - 1) + each / 2},
        PadStep{{}, each / 2 + 4},
    });
    m_memory.fresh();
}
bool Routines::wait_free(int frames){
    int free_for = 0;
    return wait_until([&]{
        free_for = m_memory.free_to_walk() ? free_for + 1 : 0;
        return free_for >= 2;
    }, frames, 3);
}

bool Routines::turn(Step step){
    for (int c = 0; c < 4; c++){
        if (m_memory.facing() == step){
            return true;
        }
        press(step_button(step), 2, 10);
        wait_free(30);
    }
    return m_memory.facing() == step;
}

bool Routines::battle_on_the_way(){
    if (m_wild == Wild::STOP || m_memory.battle() == 2){
        m_why = m_memory.battle() == 2 ? "a trainer battle has begun" : "a wild Pokemon has come";
        return false;
    }
    Orders orders;
    orders.what = m_wild == Wild::RUN ? Orders::What::RUN : Orders::What::WIN;
    const uint8_t map = m_memory.map();
    const Fight end = fight(orders);
    look();
    if (end == Fight::OVER && m_memory.map() != map){
        m_why = "the battle was lost";
        return false;
    }
    return end == Fight::OVER;
}

Routines::Arrival Routines::go(const Goal& goal){
    std::vector<Tile> blocked;
    int without_progress = 0;
    //  Where he came onto a map, and how many times: doors that are open in the
    //  game's own map and closed now can send him to and fro.
    std::map<std::pair<uint8_t, std::pair<int, int>>, int> arrivals;
    int last_map = -1;
    while (!out_of_time()){
        m_memory.fresh();
        if (!wait_free(16)){
            const std::string before = m_said + m_page[0];
            const Now now = read_on(900);
            if (now == Now::BATTLE){
                if (m_memory.battle() != 0 && !battle_on_the_way()){
                    return Arrival::STOPPED;
                }
                continue;
            }
            if (now == Now::MENU){
                m_why = "a question or a menu waits";
                return Arrival::STOPPED;
            }
            if (now == Now::BUSY){
                m_why = "something still runs";
                return Arrival::STOPPED;
            }
            if (m_said != before){
                m_why = "a text came";
                return Arrival::STOPPED;
            }
        }
        look();
        const Tile from = m_memory.player();
        const uint8_t map = m_memory.map();
        const bool surfing = m_memory.surfing();
        if (last_map >= 0 && last_map != map && ++arrivals[{map, {from.x, from.y}}] >= 4){
            m_why = " The way there goes round in circles: something on it is closed.";
            return Arrival::NO_WAY;
        }
        last_map = map;
        const Abilities able = abilities();
        Route route = m_world.find(from, surfing, able, blocked, false, false, goal);
        if (!route.found && !blocked.empty()){
            blocked.clear();
            route = m_world.find(from, surfing, able, blocked, false, false, goal);
        }
        if (!route.found){
            route = m_world.find(from, surfing, able, blocked, true, false, goal);
        }
        if (!route.found){
            const bool cut = route.needs_cut;
            const bool surf = route.needs_surf;
            route = m_world.find(from, surfing, able, blocked, true, true, goal);
            m_why = std::string(cut ? " A tree that needs CUT is in the way." : "") + (surf ? " Water that needs SURF is in the way." : "");
            if (!route.found || route.hops.empty() || (route.hops[0].map == map && route.hops.size() == 1 && !route.clear)){
                return Arrival::NO_WAY;
            }
        }
        if (route.hops.empty()){
            return Arrival::THERE;
        }
        const bool stays = std::all_of(route.hops.begin(), route.hops.end(), [&](const Hop& hop){ return hop.map == map; });
        take_hops(route, blocked);
        m_memory.fresh();
        if (stays && m_memory.battle() == 0 && m_memory.map() != map){
            //  A hole in the floor, a trap door: that may be what was wanted.
            wait_free(300);
            m_why = "the way over " + place_words(route.hops.back().to) + " ended on another map";
            return Arrival::STOPPED;
        }
        if (m_memory.map() == map && m_memory.player() == from && m_memory.surfing() == surfing){
            without_progress++;
            if (without_progress >= 8 && m_memory.free_to_walk()){
                m_why = "something at " + place_words(route.hops[0].to) + " does not let the player through";
                return Arrival::STOPPED;
            }
        }else{
            without_progress = 0;
        }
    }
    return Arrival::LATE;
}

bool Routines::take_hops(const Route& route, std::vector<Tile>& blocked){
    const uint8_t map = m_memory.map();
    for (size_t c = 0; c < route.hops.size() && !out_of_time();){
        const Hop& hop = route.hops[c];
        const Tile from = m_memory.player();
        switch (hop.way){
        case Way::WALK:{
            size_t count = 1;
            while (count < 8 && c + count < route.hops.size() && route.hops[c + count].way == Way::WALK && route.hops[c + count].step == hop.step){
                count++;
            }
            const Tile to = route.hops[c + count - 1].to;
            hold_steps(hop.step, (int)count);
            if (!wait_free(24)){
                return false;
            }
            const Tile now = m_memory.player();
            if (m_memory.map() != map || now != to){
                if (now == from && m_memory.map() == map){
                    //  Nothing moved. In Yellow it takes longer when Pikachu
                    //  stands there.
                    for (int d = 0; d < 10 && m_memory.free_to_walk(); d++){
                        m_pad.hold({step_button(hop.step)}, 4);
                        m_memory.fresh();
                    }
                    wait_free(24);
                    if (m_memory.player() != from || m_memory.map() != map){
                        return false;
                    }
                    //  Somebody walked there, or the program is wrong about
                    //  the place.
                    const Tile ahead = next_tile(from, hop.step);
                    look();
                    if (m_world.live().person_at(ahead) == nullptr && m_memory.facing() == hop.step){
                        blocked.push_back(ahead);
                    }
                }
                return false;
            }
            c += count;
            break;
        }
        case Way::JUMP:
            hold_steps(hop.step, 1);
            wait_until([&]{ return m_memory.player() == hop.to || m_memory.battle() != 0; }, 60);
            if (!wait_free(60) || m_memory.player() != hop.to){
                if (m_memory.player() == from){
                    blocked.push_back(hop.to);
                }
                return false;
            }
            c++;
            break;
        case Way::SLIDE:
            hold_steps(hop.step, 1);
            wait_until([&]{ return (m_memory.player() == hop.to && m_memory.free_to_walk()) || m_memory.battle() != 0 || m_memory.window_open(); }, 600, 6);
            if (!wait_free(60) || m_memory.player() != hop.to){
                return false;
            }
            c++;
            break;
        case Way::CROSS:
            hold_steps(hop.step, 1);
            if (!wait_until([&]{ return m_memory.map() != map || m_memory.battle() != 0; }, 60)){
                blocked.push_back(from);
            }
            wait_free(60);
            return false;       //  A new map: the way is looked up again.
        case Way::EXIT:{
            const auto gone = [&]{ return m_memory.map() != map || m_memory.player() != from || m_memory.battle() != 0 || m_memory.window_open(); };
            if (hop.by_itself && c == 0){
                //  The player came out here: it only works when he steps on it.
                for (const Step step : {Step::DOWN, Step::UP, Step::LEFT, Step::RIGHT}){
                    const Tile beside = next_tile(from, step);
                    const Ground ground = m_world.live().ground(beside);
                    if (
                        (ground == Ground::FLOOR || ground == Ground::GRASS) && m_world.live().person_at(beside) == nullptr &&
                        m_world.live().exit_at(beside) == nullptr && m_world.live().inside(beside)
                    ){
                        hold_steps(step, 1);
                        wait_free(60);
                        return false;
                    }
                }
                return false;
            }
            if (!hop.by_itself){
                m_pad.play({PadStep{{step_button(hop.step)}, 12}, PadStep{{}, 4}});
                m_memory.fresh();
            }
            if (!wait_until(gone, 120)){
                return false;
            }
            //  Out of a door he takes a step by himself.
            wait(20);
            wait_free(180);
            return false;
        }
        case Way::CUT:
        case Way::SURF:
            if (!turn(hop.step)){
                return false;
            }
            if (!use_field_move(hop.way == Way::CUT ? MOVE_CUT : MOVE_SURF)){
                blocked.push_back(hop.to);
            }
            return false;
        case Way::UNLOCK:
            if (!turn(hop.step)){
                return false;
            }
            press("A", 5, 15);
            read_on(600);
            take_said();
            look();
            if (m_world.live().ground(hop.to) == Ground::LOCKED){
                blocked.push_back(hop.to);
            }
            return false;
        }
    }
    return true;
}

Routines::Arrival Routines::go_to_face(const std::function<Tile()>& place, bool from_below){
    //  The way may lead over other maps and back: it stays on this one.
    const uint8_t number = m_memory.map();
    Tile last{-100, -100};
    for (int c = 0; c < 4; c++){
        const Arrival arrival = go([&](const MapData& map, Tile here){
            if (m_memory.map() == number){
                last = place();
            }
            Step step = Step::UP;
            return map.number == number && here != last && World::can_face(map, here, last, step) && (!from_below || step == Step::UP);
        });
        if (from_below && arrival == Arrival::NO_WAY){
            return go_to_face(place, false);
        }
        if (arrival != Arrival::THERE){
            return arrival;
        }
        look();
        Step way = Step::UP;
        if (World::can_face(m_world.live(), m_memory.player(), place(), way) && turn(way)){
            //  (Somebody who walks may have gone on.)
            look();
            Step again = Step::UP;
            if (World::can_face(m_world.live(), m_memory.player(), place(), again) && again == way){
                return Arrival::THERE;
            }
        }
    }
    m_why = "it does not stand still";
    return Arrival::STOPPED;
}


std::string Routines::place_now(){
    m_memory.fresh();
    return map_name(m_memory.map()) + " " + place_words(m_memory.player());
}

Routines::Target Routines::target_by_number(const ToolInput& input){
    using Kind = Target::Kind;
    Target ret;
    const int number = input.integer("map_number", 0, 0, 0xffff);
    ret.maps = {(uint8_t)number};
    ret.name = map_name((uint8_t)number);
    ret.person = input.integer("person_number", 0, 0, 15);
    if (ret.person > 0){
        ret.kind = Kind::PERSON;
        ret.name = "person " + to_string(ret.person) + " of " + ret.name;
    }else if (input.has("x") && input.has("y")){
        ret.kind = Kind::TILE;
        ret.tile = Tile{input.integer("x", 0, 0, 255), input.integer("y", 0, 0, 255)};
        ret.name = place_words(ret.tile) + " of " + ret.name;
    }else{
        ret.kind = Kind::MAP;
    }
    return ret;
}

Routines::Target Routines::find_target(const ToolInput& input, const std::string& key){
    using Kind = Target::Kind;
    Target ret;
    look();
    if (input.has("map_number")){
        return target_by_number(input);
    }
    const MapData& map = m_world.live();
    if (input.has("x") && input.has("y")){
        ret.kind = Kind::TILE;
        ret.tile = Tile{input.integer("x", 0, 0, 255), input.integer("y", 0, 0, 255)};
        ret.name = place_words(ret.tile);
        if (!map.inside(ret.tile)){
            ret.kind = Kind::NONE;
            ret.problem = "This map goes from (0, 0) to " + place_words(Tile{map.width - 1, map.height - 1}) + ".";
        }
        return ret;
    }
    const std::string text = input.text(key);
    const std::string word = short_form(text);
    ret.name = text;
    if (word.empty()){
        ret.problem = "Say where to: a name, or x and y.";
        return ret;
    }

    //  "(5, 6)"
    {
        std::vector<int> numbers;
        bool only_numbers = true;
        std::string digits;
        for (const char letter : text + " "){
            if (letter >= '0' && letter <= '9'){
                digits += letter;
                continue;
            }
            only_numbers = only_numbers && !((letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z'));
            if (!digits.empty() && digits.size() < 4){
                numbers.push_back(std::stoi(digits));
            }
            digits.clear();
        }
        if (only_numbers && numbers.size() == 2){
            ret.kind = Kind::TILE;
            ret.tile = Tile{numbers[0], numbers[1]};
            return ret;
        }
    }

    const std::pair<const char*, Step> sides[] = {
        {"north", Step::UP}, {"up", Step::UP}, {"south", Step::DOWN}, {"down", Step::DOWN},
        {"west", Step::LEFT}, {"left", Step::LEFT}, {"east", Step::RIGHT}, {"right", Step::RIGHT},
    };
    for (const std::pair<const char*, Step>& side : sides){
        if (word == side.first){
            const Connection& next = map.connections[(size_t)side.second];
            if (!next.there){
                ret.problem = "There is no map " + std::string(side.first) + " of here; \"map\" shows the exits.";
                return ret;
            }
            ret.kind = Kind::MAP;
            ret.maps = {next.map};
            ret.name = map_name(next.map);
            return ret;
        }
    }
    if (word == "outside" || word == "out" || word == "exit" || word == "theexit"){
        ret.kind = map.outside() ? Kind::NONE : Kind::OUTSIDE;
        ret.problem = "The player is outside already.";
        return ret;
    }
    if (word == "pokemoncenter" || word == "pokecenter" || word == "center"){
        ret.kind = Kind::CENTER;
        ret.name = "a Pokemon Center";
        return ret;
    }
    if (word == "pc" && map.tileset == Tilesets::POKECENTER){
        ret.kind = Kind::FACE;
        ret.tile = Tile{13, 3};
        return ret;
    }

    //  People and things of this map. Of several the closest.
    const Tile player = m_memory.player();
    const auto distance = [&](Tile place){ return std::abs(place.x - player.x) + std::abs(place.y - player.y); };
    int best = 100000;
    for (const Person& person : map.people){
        if (person.gone){
            continue;
        }
        const std::string label = person_label(m_memory, person);
        const std::string number = to_string(person.number);
        const std::string whole = short_form(label);
        std::vector<std::string> names = {
            whole, "person" + number, "trainer" + number, number.size() == word.size() ? number : "-",
            short_form(person_name(m_memory.edition(), person.picture)),
        };
        if (person.trainer != 0){
            names.push_back(short_form(trainer_name(person.trainer)));
        }
        if (person.item != 0){
            names.push_back(short_form(item_name(person.item)));
            names.push_back("item");
            names.push_back("itemball");
        }
        if (is_boulder(m_memory.edition(), person.picture)){
            names.push_back("boulder");
        }
        bool matches = false;
        for (const std::string& name : names){
            matches = matches || name == word || "the" + word == name;
        }
        if (matches && distance(person.at) < best){
            best = distance(person.at);
            ret.kind = Kind::PERSON;
            ret.person = person.number;
            ret.name = label;
        }
    }
    if (ret.kind != Kind::NONE){
        return ret;
    }
    for (size_t c = 0; c < map.signs.size(); c++){
        if (word == "sign" + to_string(c + 1) || (word == "sign" && distance(map.signs[c].at) < best)){
            best = distance(map.signs[c].at);
            ret.kind = Kind::FACE;
            ret.tile = map.signs[c].at;
            ret.name = "sign " + to_string(c + 1);
        }
    }
    if (ret.kind != Kind::NONE){
        return ret;
    }

    //  A map: its whole name, or a part of names.
    std::vector<uint8_t> parts;
    for (int c = 0; c < Maps::COUNT; c++){
        const std::string name = short_form(map_name((uint8_t)c));
        if (name.empty()){
            continue;
        }
        if (name == word){
            ret.maps.push_back((uint8_t)c);
        }else if (holds(name, word)){
            parts.push_back((uint8_t)c);
        }
    }
    if (ret.maps.empty()){
        //  A part is good enough when it means places right here, or only one.
        for (const uint8_t part : parts){
            bool beside = std::any_of(map.exits.begin(), map.exits.end(), [&](const Exit& exit){ return exit.map == part; });
            for (const Connection& side : map.connections){
                beside = beside || (side.there && side.map == part);
            }
            if (beside || parts.size() == 1){
                ret.maps.push_back(part);
            }
        }
    }
    if (ret.maps.size() >= 1){
        ret.kind = Kind::MAP;
        ret.name = map_name(ret.maps[0]);
        return ret;
    }
    ret.problem = "Nothing here is called \"" + text + "\".";
    if (!parts.empty()){
        ret.problem += " Did you mean";
        for (size_t c = 0; c < parts.size() && c < 8; c++){
            ret.problem += (c == 0 ? " " : ", ") + map_name(parts[c]);
        }
        ret.problem += "?";
    }else{
        ret.problem += " \"map\" lists the people, signs, items and exits here; the names of towns, routes and buildings work from everywhere.";
    }
    return ret;
}

Routines::Arrival Routines::go_to(const Target& target){
    using Kind = Target::Kind;
    const uint8_t number = target.maps.empty() ? m_memory.map() : target.maps[0];
    while ((target.kind == Kind::FACE || target.kind == Kind::PERSON) && m_memory.map() != number){
        //  On another map: first to where it stands as the cartridge has it.
        const Arrival arrival = go([&](const MapData& map, Tile here){
            if (map.number != number){
                return false;
            }
            Tile thing = target.tile;
            for (const Person& person : map.people){
                if (target.kind == Kind::PERSON && person.number == target.person){
                    thing = person.at;
                }
            }
            Step step = Step::UP;
            return here != thing && World::can_face(map, here, thing, step);
        });
        if (arrival != Arrival::THERE){
            return arrival;
        }
        m_memory.fresh();
    }
    switch (target.kind){
    case Kind::TILE:
        return go([&](const MapData& map, Tile here){ return map.number == number && here == target.tile; });
    case Kind::FACE:
        //  (A switch or a machine on a wall only answers from below; a sign and a
        //  person from every side.)
        return go_to_face([&]{ return target.tile; }, short_form(target.name).compare(0, 4, "sign") != 0);
    case Kind::PERSON:
        return go_to_face([&]{
            for (const Person& person : m_world.live().people){
                if (person.number == target.person && !person.gone && m_world.live().number == number){
                    return person.at;
                }
            }
            return Tile{-100, -100};
        }, false);
    case Kind::MAP:
        return go([&](const MapData& map, Tile){
            return std::find(target.maps.begin(), target.maps.end(), map.number) != target.maps.end();
        });
    case Kind::OUTSIDE:
        return go([&](const MapData& map, Tile){
            return map.outside() || (map.width == 0 && map.number < Maps::FIRST_INDOOR);
        });
    case Kind::CENTER:
        return go([&](const MapData& map, Tile){
            return is_center(map) && std::find(target.leave_out.begin(), target.leave_out.end(), map.number) == target.leave_out.end();
        });
    default:
        m_why = target.problem;
        return Arrival::NO_WAY;
    }
}

PlayResult Routines::arrival_result(Arrival arrival, const std::string& where){
    switch (arrival){
    case Arrival::THERE:
        return finish("Arrived: " + place_now() + ".");
    case Arrival::STOPPED:
        return finish("Stopped at " + place_now() + ": " + m_why + ".");
    case Arrival::LATE:
        return finish("On the way to " + where + ", now at " + place_now() + ". Call it again to go on.");
    default:
        break;
    }
    std::string text = "The program finds no way from " + place_now() + " to " + where + "." + m_why;
    if (!m_world.knows_the_world()){
        text += " (This emulator does not give the program the maps of the cartridge: only what is on the screen is known.)";
    }else if (m_why.empty()){
        text += " Look at the map: a person, a boulder or a step of the story is in the way.";
    }
    return finish(text, true);
}

PlayResult Routines::walk_to(const ToolInput& input){
    set_wild(input);
    if (!m_memory.in_game()){
        return tool_error("No game is on yet: use choose, for example [\"START\", \"NEW GAME\"].");
    }
    if (m_memory.battle() != 0){
        return tool_error("A battle runs: use battle.");
    }
    if (!m_memory.free_to_walk() && !close_menus()){
        return finish("The player cannot walk now.", true);
    }
    const Target target = find_target(input, "to");
    if (target.kind == Target::Kind::NONE){
        return tool_error(target.problem);
    }
    return arrival_result(go_to(target), target.name);
}

PlayResult Routines::talk(const ToolInput& input){
    set_wild(input);
    if (m_memory.battle() != 0){
        return tool_error("A battle runs: use battle.");
    }
    if (!m_memory.in_game() || !wait_free(30)){
        //  A text is open: read it on.
        const Now now = read_on(1800);
        return finish(now == Now::BATTLE ? "A battle has begun." : now == Now::BUSY ? "Something still runs: call talk again to read on." : "");
    }
    Tile thing = next_tile(m_memory.player(), m_memory.facing());
    if (input.has("to") || input.has("map_number") || (input.has("x") && input.has("y"))){
        Target target = find_target(input, "to");
        if (target.kind == Target::Kind::TILE){
            target.kind = Target::Kind::FACE;
        }
        if (target.kind == Target::Kind::NONE){
            return tool_error(target.problem);
        }
        if (target.kind != Target::Kind::FACE && target.kind != Target::Kind::PERSON){
            return tool_error("talk is for a person, a sign or a thing on this map. Go there with walk_to first.");
        }
        const Arrival arrival = go_to(target);
        if (arrival != Arrival::THERE){
            return arrival_result(arrival, target.name);
        }
        thing = next_tile(m_memory.player(), m_memory.facing());
    }
    const size_t bag = m_memory.bag().size();
    for (int c = 0; c < 3; c++){
        const std::string before = m_said;
        const uint8_t map = m_memory.map();
        press("A", 5, 5);
        if (wait_until([&]{ return !m_memory.free_to_walk(); }, 30)){
            const Now now = read_on(MOST_FRAMES - std::min(MOST_FRAMES - 600, m_pad.frames()));
            look();
            if (now == Now::FREE && m_said == before && m_memory.map() == map && c < 2){
                //  That was only the end of a battle on the way.
                continue;
            }
            std::string text =
                now == Now::BATTLE ? "A battle has begun." :
                now == Now::BUSY ? "Something still runs: call talk again to read on." : "";
            if (bag >= BAG_PLACES && holds(short_form(m_said), "nomoreroom")){
                text = "The bag is full: clean_bag makes room.";
            }
            return finish(text);
        }
    }
    look();
    return finish("Nothing answers: in front is " + what_is_at(m_memory, m_world.live(), thing) + " at " + place_words(thing) + ".", true);
}

PlayResult Routines::choose(const ToolInput& input){
    const std::vector<std::string> entries = input.words("entries");
    if (entries.empty()){
        return tool_error("Give \"entries\": the words to choose, in order.");
    }
    if (m_memory.battle() != 0 && m_memory.menu().kind == Menu::Kind::BATTLE){
        return tool_error("In the battle menu use battle (win, run, catch, move, switch, item).");
    }
    std::string done;
    for (const std::string& entry : entries){
        const std::string word = short_form(entry);
        if (word == "start"){
            if (!open_start_menu("")){
                return finish("The start menu does not open." + (done.empty() ? done : " Done before: " + done + "."), true);
            }
        }else if (word == "back" || word == "b"){
            press("B", 4, 14);
        }else if (word == "close"){
            close_menus();
        }else{
            //  A text before the menu is read first.
            const Now now = read_on(900);
            const Menu menu = m_memory.menu();
            if (now != Now::MENU && menu.kind == Menu::Kind::NONE){
                return finish("There is no menu for \"" + entry + "\"." + (done.empty() ? done : " Done before: " + done + "."), true);
            }
            if (menu.kind == Menu::Kind::NAMING){
                return finish("Letters wait for a name: use type_name.", true);
            }
            bool good = false;
            if (menu.kind == Menu::Kind::QUANTITY){
                const int count = std::atoi(entry.c_str());
                good = count > 0 && answer_quantity(count);
            }else{
                if (menu.find(entry) < 0){
                    return finish("\"" + entry + "\" is not in this menu." + (done.empty() ? done : " Done before: " + done + "."), true);
                }
                good = pick(entry);
            }
            if (!good){
                return finish("\"" + entry + "\" could not be chosen." + (done.empty() ? done : " Done before: " + done + "."), true);
            }
        }
        if (word == "continue"){
            //  What was saved is shown first, and A goes on.
            for (int c = 0; c < 6 && !m_memory.free_to_walk() && m_memory.menu().kind == Menu::Kind::NONE; c++){
                wait(30);
                press("A", 5, 60);
            }
        }
        done += (done.empty() ? "" : ", ") + entry;
        if (out_of_time()){
            break;
        }
    }
    const Now now = read_on(1500);
    return finish("Chosen: " + done + "." + (now == Now::BATTLE ? " A battle runs." : now == Now::BUSY ? " Something still runs." : ""));
}


//
//  Boulders
//

bool plan_pushes(const MapData& map, Tile player, int number, Tile to, std::vector<Push>& pushes){
    pushes.clear();
    Tile from{-1, -1};
    for (const Person& person : map.people){
        if (person.number == number && !person.gone){
            from = person.at;
        }
    }
    const auto open_to = [&](Tile place){
        const Ground ground = map.ground(place);
        const Person* const person = map.person_at(place);
        return
            map.inside(place) && (person == nullptr || person->number == number) &&
            (ground == Ground::FLOOR || ground == Ground::GRASS);
    };
    //  Where the player can walk to while the boulder lies there.
    const auto reach = [&](Tile start, Tile boulder){
        std::set<std::pair<int, int>> seen = {{start.x, start.y}};
        std::deque<Tile> open = {start};
        while (!open.empty()){
            const Tile here = open.front();
            open.pop_front();
            for (const Step step : STEPS){
                const Tile next = next_tile(here, step);
                if (next == boulder || !open_to(next) || is_hole(map.number, next) || not_level(map.tileset, map.tile(here), map.tile(next), false)){
                    continue;
                }
                if (seen.insert({next.x, next.y}).second){
                    open.push_back(next);
                }
            }
        }
        return seen;
    };
    struct State{
        Tile boulder;
        Tile player;
        int from = -1;
        Step step = Step::UP;
    };
    std::vector<State> states = {State{from, player, -1, Step::UP}};
    std::set<std::array<int, 3>> known;
    for (size_t c = 0; c < states.size() && c < 6000; c++){
        const State state = states[c];
        if (state.boulder == to){
            for (int one = (int)c; states[(size_t)one].from >= 0; one = states[(size_t)one].from){
                pushes.push_back(Push{states[(size_t)states[(size_t)one].from].boulder, states[(size_t)one].step});
            }
            std::reverse(pushes.begin(), pushes.end());
            return true;
        }
        const std::set<std::pair<int, int>> places = reach(state.player, state.boulder);
        for (const Step step : STEPS){
            const Tile next = next_tile(state.boulder, step);
            const Tile behind{2 * state.boulder.x - next.x, 2 * state.boulder.y - next.y};
            if (
                places.count({behind.x, behind.y}) == 0 || !open_to(next) ||
                ((map.exit_at(next) != nullptr || is_hole(map.number, next)) && next != to) ||
                not_level(map.tileset, map.tile(state.boulder), map.tile(next), false)
            ){
                continue;
            }
            if (known.insert({next.x, next.y, (int)step}).second){
                //  (The player stays where he pushed from.)
                states.push_back(State{next, behind, (int)c, step});
            }
        }
    }
    return false;
}

PlayResult Routines::push_boulder(const ToolInput& input){
    look();
    const uint8_t map = m_memory.map();
    const auto boulder_number = [&](Tile place){
        const Person* const person = m_world.live().person_at(place);
        return person != nullptr && is_boulder(m_memory.edition(), person->picture) ? person->number : 0;
    };
    const auto boulder_place = [&](int number){
        for (const Person& person : m_world.live().people){
            if (person.number == number && !person.gone){
                return person.at;
            }
        }
        return Tile{-1, -1};
    };
    //  Against it twice: the first time the game only remembers it.
    const auto push = [&](int number, Step step){
        const Tile before = boulder_place(number);
        for (int c = 0; c < 4 && !out_of_time(); c++){
            m_pad.play({PadStep{{step_button(step)}, 20}, PadStep{{}, 30}});
            wait_free(60);
            look();
            if (boulder_place(number) != before || m_memory.map() != map){
                return true;
            }
        }
        return false;
    };

    const std::string direction = input.word("direction");
    if (!direction.empty()){
        for (const Step step : STEPS){
            if (step_word(step) != direction){
                continue;
            }
            Tile beside = next_tile(m_memory.player(), step);
            if (boulder_number(beside) == 0 && boulder_number(next_tile(beside, step)) != 0 && m_world.live().ground(beside) == Ground::FLOOR){
                //  After a push the player stands one step behind it.
                hold_steps(step, 1);
                wait_free(60);
                look();
                beside = next_tile(m_memory.player(), step);
            }
            const int number = boulder_number(beside);
            if (number == 0){
                return finish("There is no boulder on that side.", true);
            }
            return push(number, step) ?
                finish("Pushed. The player is at " + place_now() + ".") :
                finish("The boulder does not move: something is behind it.", true);
        }
        return finish("\"direction\" is up, down, left or right.", true);
    }

    const Tile from{input.integer("x", -1, 0, 255), input.integer("y", -1, 0, 255)};
    const Tile to{input.integer("to_x", -1, 0, 255), input.integer("to_y", -1, 0, 255)};
    const int number = boulder_number(from);
    if (number == 0){
        std::string text = "No boulder is at " + place_words(from) + ". Boulders here:";
        for (const Person& person : m_world.live().people){
            if (!person.gone && is_boulder(m_memory.edition(), person.picture)){
                text += " " + place_words(person.at);
            }
        }
        return finish(text + ".", true);
    }

    std::vector<Push> pushes;
    if (!plan_pushes(m_world.live(), m_memory.player(), number, to, pushes)){
        return finish("The program finds no pushes that bring the boulder from " + place_words(from) + " to " + place_words(to) + ". Leave the map and come back to have it at its first place.", true);
    }

    if ((m_memory.read8(m_memory.at().wStatusFlags1) & 0x01) == 0 && !use_field_move(MOVE_STRENGTH)){
        return finish("STRENGTH could not be used" + (m_why.empty() ? std::string(".") : ": " + m_why), true);
    }
    take_said();
    struct Stay{
        World& world;
        explicit Stay(World& here) : world(here){ world.stay_here(true); }
        ~Stay(){ world.stay_here(false); }
        Stay(const Stay&) = delete;
        Stay& operator=(const Stay&) = delete;
    } stay(m_world);
    size_t done = 0;
    for (const Push& one : pushes){
        look();
        const Tile boulder = boulder_place(number);
        if (out_of_time()){
            return finish("The boulder is at " + place_words(boulder) + " now, " + to_string(done) + " of " + to_string(pushes.size()) + " pushes done. Call it again from there.");
        }
        const Tile next = next_tile(boulder, one.step);
        const Tile behind{2 * boulder.x - next.x, 2 * boulder.y - next.y};
        const Arrival arrival = go([&](const MapData& where, Tile here){ return where.live && here == behind; });
        if (arrival != Arrival::THERE){
            return arrival == Arrival::LATE ?
                finish("The boulder is at " + place_words(boulder) + " now, " + to_string(done) + " of " + to_string(pushes.size()) + " pushes done. Call it again from there.") :
                arrival_result(arrival, "the boulder");
        }
        if (!push(number, one.step)){
            return finish("The boulder at " + place_words(boulder) + " does not move " + step_word(one.step) + ".", true);
        }
        done++;
        if (m_memory.map() != map || m_memory.battle() != 0){
            break;
        }
    }
    look();
    if (!m_memory.free_to_walk()){
        read_on(600);
    }
    const Tile last = boulder_place(number);
    return finish(last.x < 0 ? "The boulder fell through the hole." : "The boulder is at " + place_words(last) + ".");
}


//
//  Battles
//

std::string Routines::battle_answer(const std::string& text){
    if (holds(text, "usenextpokemon")){
        return "YES";
    }
    if (holds(text, "changepokemon") || holds(text, "nickname")){
        return "NO";
    }
    return "";
}

Routines::Fight Routines::fight(const Orders& orders){
    using What = Orders::What;
    const bool one_turn = orders.what == What::MOVE || orders.what == What::SWITCH || orders.what == What::ITEM;
    const auto low = [&]{
        const Member own = m_memory.own_fighter();
        return own.max_hp > 0 && own.hp * 100 < orders.stop_below * own.max_hp;
    };
    m_low = low();
    m_switched = false;
    m_turns.clear();
    int runs = 0;
    int questions = 0;
    while (true){
        const Now now = read_on(1200);
        if (now == Now::FREE){
            return Fight::OVER;
        }
        if (now == Now::BUSY){
            if (out_of_time()){
                return Fight::LATE;
            }
            continue;
        }
        if (now == Now::BATTLE){
            if (one_turn && !m_turns.empty()){
                m_why = "the turn is over";
                return Fight::STOPPED;
            }
            if (out_of_time()){
                return Fight::LATE;
            }
            if (orders.what == What::RUN && ++runs > 8){
                m_why = "it did not work eight times";
                return Fight::STOPPED;
            }
            if (orders.stop_below > 0 && !one_turn && orders.what != What::RUN && !m_low && low()){
                m_low = true;
                m_why = "the HP are low";
                return Fight::STOPPED;
            }
            if (m_turns.size() >= 60 || !fight_turn(orders)){
                m_why = m_why.empty() ? std::string("it goes on and on") : m_why;
                return Fight::FAILED;
            }
            questions = 0;
            continue;
        }

        const Menu menu = m_memory.menu();
        if (++questions > 12){
            m_why = "a menu does not go away";
            return Fight::STOPPED;
        }
        switch (menu.kind){
        case Menu::Kind::PARTY:{
            //  The one in front has fainted.
            const std::vector<Member> team = m_memory.team();
            BattleBrain::Situation situation = m_memory.situation(false);
            situation.mine.hp = 0;
            int member = -1;
            if (orders.what == What::SWITCH && m_turns.empty()){
                member = find_member(orders.word);
                if (member >= 0 && (team[(size_t)member].hp == 0 || member == m_memory.fighting_member())){
                    member = -1;
                }
            }
            if (member < 0 && !situation.bench.empty()){
                const BattleBrain::Choice best = BattleBrain::choices(situation).front();
                int at = 0;
                for (size_t c = 0; c < team.size(); c++){
                    if ((int)c == m_memory.fighting_member() || team[c].hp == 0){
                        continue;
                    }
                    if (at == best.index || member < 0){
                        member = (int)c;
                    }
                    at++;
                }
            }
            if (member < 0 || !send_in(member)){
                press("B", 4, 14);
                break;
            }
            m_turns.push_back("sent in " + team[(size_t)member].species_name);
            break;
        }
        case Menu::Kind::PLAIN:{
            const std::string text = short_form(m_said.substr(m_said.size() > 200 ? m_said.size() - 200 : 0) + m_page[0] + m_page[1]);
            const std::string page = short_form(m_page[0] + m_page[1]);
            const std::string answer = battle_answer(page.empty() ? text : page);
            if (answer.empty() || !pick(answer)){
                if (menu.find("STATS") >= 0){
                    press("B", 4, 14);
                    break;
                }
                m_why = "a question waits";
                return Fight::STOPPED;
            }
            break;
        }
        case Menu::Kind::NAMING:
            m_why = "a name can be written";
            return Fight::STOPPED;
        default:
            //  A list that was left open.
            press("B", 4, 14);
            break;
        }
    }
}

bool Routines::use_move(int index){
    if (m_memory.menu().kind != Menu::Kind::MOVES){
        if (!pick(0)){
            return false;
        }
        if (!wait_until([&]{ return m_memory.menu().kind == Menu::Kind::MOVES; }, 60)){
            //  Without PP the game does not ask for a move.
            return m_memory.menu().kind != Menu::Kind::BATTLE;
        }
    }
    return pick(index);
}
bool Routines::send_in(int member){
    if (m_memory.menu().kind == Menu::Kind::BATTLE && !pick("PKMN")){
        return false;
    }
    if (!wait_until([&]{ return m_memory.menu().kind == Menu::Kind::PARTY; }, 120)){
        return false;
    }
    wait(4);
    if (!pick(member)){
        return false;
    }
    if (wait_until([&]{ return m_memory.menu().kind == Menu::Kind::PLAIN; }, 24) && m_memory.menu().find("SWITCH") >= 0){
        return pick("SWITCH");
    }
    return true;
}

uint8_t Routines::best_ball(const std::string& word){
    if (!word.empty()){
        const uint8_t item = find_item(word, true);
        return item >= Items::MASTER_BALL && item <= Items::POKE_BALL ? item : (uint8_t)0;
    }
    //  The better ones for what is hard to catch.
    const int rate = m_memory.read8((uint16_t)(m_memory.at().wEnemyMon + 7));
    const bool hard = rate < 60;
    const uint8_t order[3] = {
        hard ? Items::ULTRA_BALL : Items::POKE_BALL, Items::GREAT_BALL, hard ? Items::POKE_BALL : Items::ULTRA_BALL,
    };
    for (const uint8_t item : order){
        if (m_memory.count_of(item) > 0){
            return item;
        }
    }
    return 0;
}

bool Routines::fight_turn(const Orders& orders){
    using What = Orders::What;
    using Kind = BattleBrain::Choice::Kind;
    m_why.clear();
    const bool wild = m_memory.battle() == 1;
    const std::vector<Member> team = m_memory.team();
    if (m_memory.safari_battle()){
        const bool runs = orders.what == What::RUN;
        if (!runs && orders.what != What::CATCH && short_form(orders.word) != "bait" && short_form(orders.word) != "rock"){
            m_why = "in the Safari Zone only catch and run work (or item with BAIT or ROCK)";
            return false;
        }
        const std::string entry = runs ? "RUN" : short_form(orders.word) == "bait" ? "BAIT" : short_form(orders.word) == "rock" ? "THROW ROCK" : "BALL";
        m_turns.push_back(entry);
        return pick(entry);
    }

    const auto take_item = [&](uint8_t item, const std::string& on){
        if (!pick("ITEM") || !wait_until([&]{ return m_memory.menu().kind == Menu::Kind::LIST; }, 90)){
            m_why = "the bag does not open";
            return false;
        }
        wait(4);
        if (!pick(item_name(item))){
            m_why = item_name(item) + " could not be chosen";
            press("B", 4, 14);
            return false;
        }
        m_turns.push_back(item_name(item));
        if (wait_until([&]{ return m_memory.menu().kind == Menu::Kind::PARTY; }, 60)){
            wait(4);
            const int member = on.empty() ? m_memory.fighting_member() : find_member(on);
            if (member < 0 || !pick(member)){
                m_why = "nobody in the team is called \"" + on + "\"";
                press("B", 4, 14);
                return false;
            }
        }
        return true;
    };
    const auto take_move = [&](int index){
        const Member own = m_memory.own_fighter();
        if (!use_move(index)){
            m_why = "the move could not be chosen";
            return false;
        }
        m_turns.push_back(index < (int)own.moves.size() ? own.moves[(size_t)index].name : "Struggle");
        m_switched = false;
        return true;
    };

    switch (orders.what){
    case What::RUN:
        if (!wild){
            m_why = "nobody can run from a trainer";
            return false;
        }
        m_turns.push_back("run");
        return pick("RUN");
    case What::MOVE:{
        const Member own = m_memory.own_fighter();
        for (size_t c = 0; c < own.moves.size(); c++){
            if (short_form(own.moves[c].name) == short_form(orders.word)){
                if (own.moves[c].pp == 0){
                    m_why = own.moves[c].name + " has no PP left";
                    return false;
                }
                return take_move((int)c);
            }
        }
        m_why = own.species_name + " does not know \"" + orders.word + "\"";
        return false;
    }
    case What::SWITCH:{
        const int member = find_member(orders.word);
        if (member < 0 || team[(size_t)member].hp == 0 || member == m_memory.fighting_member()){
            m_why = member < 0 ? "nobody in the team is called \"" + orders.word + "\"" : team[(size_t)member].species_name + " cannot come in";
            return false;
        }
        m_turns.push_back("sent in " + team[(size_t)member].species_name);
        if (!send_in(member)){
            m_why = "the switch did not work";
            return false;
        }
        return true;
    }
    case What::ITEM:{
        const uint8_t item = find_item(orders.word, true);
        if (item == 0){
            m_why = "\"" + orders.word + "\" is not in the bag";
            return false;
        }
        return take_item(item, orders.on);
    }
    default:
        break;
    }

    const bool to_catch = orders.what == What::CATCH;
    if (to_catch && !wild){
        m_why = "a trainer's Pokemon cannot be caught";
        return false;
    }
    const uint8_t ball = to_catch ? best_ball(orders.word) : (uint8_t)0;
    if (to_catch && ball == 0){
        m_why = "there is no such ball in the bag";
        return false;
    }
    const BattleBrain::Situation situation = m_memory.situation(to_catch);
    std::vector<BattleBrain::Choice> choices = BattleBrain::choices(situation);
    if (to_catch){
        //  Who throws the balls stays: with a switch as the best choice a ball is
        //  better than the attack that comes after it.
        choices.erase(
            std::remove_if(choices.begin(), choices.end(), [](const BattleBrain::Choice& choice){ return choice.kind == Kind::SWITCH; }),
            choices.end()
        );
    }
    if (to_catch && (ball == Items::MASTER_BALL || BattleBrain::time_for_a_ball(choices))){
        return take_item(ball, "");
    }
    for (const BattleBrain::Choice& choice : choices){
        if (choice.kind == Kind::SWITCH){
            //  (Not twice in a row, or the two would change places for ever.)
            if (m_switched || to_catch){
                continue;
            }
            int at = 0;
            for (size_t c = 0; c < team.size(); c++){
                if ((int)c == m_memory.fighting_member() || team[c].hp == 0){
                    continue;
                }
                if (at == choice.index){
                    m_switched = true;
                    m_turns.push_back("sent in " + team[c].species_name);
                    return send_in((int)c);
                }
                at++;
            }
            continue;
        }
        return take_move(choice.kind == Kind::MOVE ? choice.index : 0);
    }
    return take_move(0);
}

PlayResult Routines::battle(const ToolInput& input){
    using What = Orders::What;
    if (m_memory.battle() == 0){
        return tool_error("No battle runs.");
    }
    Orders orders;
    const std::string what = input.word("what");
    const std::pair<const char*, What> names[] = {
        {"win", What::WIN}, {"run", What::RUN}, {"catch", What::CATCH}, {"move", What::MOVE}, {"switch", What::SWITCH}, {"item", What::ITEM},
    };
    bool known = false;
    for (const std::pair<const char*, What>& name : names){
        if (what == name.first){
            orders.what = name.second;
            known = true;
        }
    }
    if (!known){
        return tool_error("\"what\" is win, run, catch, move, switch or item.");
    }
    orders.word = input.text("name");
    orders.on = input.text("on");
    orders.stop_below = input.integer("stop_below", 25, 0, 100);
    const bool own_turn = orders.what == What::MOVE || orders.what == What::SWITCH || orders.what == What::ITEM;
    if (own_turn && orders.word.empty()){
        return tool_error("\"name\" says which one.");
    }

    const uint8_t map = m_memory.map();
    const int owned = m_memory.species_owned();
    const size_t count = m_memory.team().size() + m_memory.read8(m_memory.at().wBoxCount);
    const std::string foe = m_memory.foe().species_name;
    const Fight end = fight(orders);

    std::string said = take_said();
    if (said.size() > 700){
        said = "..." + said.substr(said.size() - 700);
    }
    std::string text;
    //  "Ember (3 times), Scratch"
    for (size_t c = 0; c < m_turns.size();){
        size_t same = 1;
        while (c + same < m_turns.size() && m_turns[c + same] == m_turns[c]){
            same++;
        }
        text += (c == 0 ? "Turns: " : ", ") + m_turns[c] + (same > 1 ? " (" + to_string(same) + " times)" : "");
        c += same;
    }
    text += text.empty() ? "" : ". ";
    if (!said.empty()){
        text = "The game said: \"" + said + "\"\n" + text;
    }
    switch (end){
    case Fight::OVER:{
        const bool more = m_memory.species_owned() > owned || m_memory.team().size() + m_memory.read8(m_memory.at().wBoxCount) > count;
        const bool lost = holds(short_form(said), "blackedout") || (m_memory.map() != map && !holds(short_form(said), "gotaway"));
        text += more ? "The battle is over: " + foe + " was caught." : lost ? "The battle is over: it was lost." : "The battle is over.";
        return finish(text);
    }
    case Fight::STOPPED:{
        text += "The battle goes on: " + m_why + ".";
        if (m_why == "the HP are low"){
            const BattleBrain::Situation situation = m_memory.situation(orders.what == What::CATCH);
            text += " Call battle again to go on, or heal (item), switch or run.\n" + BattleBrain::in_words(situation, BattleBrain::choices(situation));
        }else if (m_why == "a question waits"){
            const std::string question = short_form(said);
            if (holds(question, "deleteanoldermove") || holds(question, "makeroom")){
                text += " To learn the move: choose [\"YES\", \"the move that goes\"]; to leave it: choose [\"NO\", \"YES\"].";
            }
        }else if (m_why == "a name can be written"){
            text += " Use type_name.";
        }
        return finish(text);
    }
    case Fight::FAILED:
        return finish(text + "It did not work: " + m_why + ".", true);
    default:
        return finish(text + "The battle goes on: call battle again.");
    }
}


//
//  Items, the shop, the Pokemon Center
//

int Routines::find_member(const std::string& words){
    const std::string wanted = short_form(words);
    const std::vector<Member> team = m_memory.team();
    for (size_t c = 0; c < team.size(); c++){
        const std::string number = to_string(c + 1);
        if (
            !wanted.empty() && (
                wanted == number || wanted == "member" + number || wanted == short_form(team[c].species_name) ||
                wanted == short_form(team[c].nickname) || wanted == short_form(team[c].name())
            )
        ){
            return (int)c;
        }
    }
    return -1;
}
uint8_t Routines::find_item(const std::string& words, bool in_bag){
    const std::string wanted = short_form(words);
    if (wanted.empty()){
        return 0;
    }
    const std::vector<Stack> bag = m_memory.bag();
    uint8_t part = 0;
    int parts = 0;
    for (int c = 1; c < 0xff; c++){
        const uint8_t item = (uint8_t)c;
        if (in_bag && std::none_of(bag.begin(), bag.end(), [&](const Stack& stack){ return stack.item == item; })){
            continue;
        }
        const std::string name = short_form(item_name(item));
        if (name.empty()){
            continue;
        }
        if (name == wanted || short_form(item_name_in_game(item)) == wanted){
            return item;
        }
        if (holds(name, wanted)){
            part = item;
            parts++;
        }
    }
    return parts == 1 ? part : (uint8_t)0;
}

bool Routines::set_quantity(int count){
    const int most = m_memory.read8(m_memory.at().wMaxItemQuantity);
    if (most > 0){
        count = std::min(count, most);
    }
    int without_effect = 0;
    for (int c = 0; c < 110 && without_effect < 5; c++){
        const Menu menu = m_memory.menu();
        if (menu.kind != Menu::Kind::QUANTITY){
            return false;
        }
        if (menu.current == count){
            return true;
        }
        press(menu.current < count ? "UP" : "DOWN", 3, 7);
        without_effect = m_memory.menu().current == menu.current ? without_effect + 1 : 0;
    }
    return false;
}

//  The box with the number stays on the screen while the text of the next question
//  runs, and that text may wait for a button of its own.
bool Routines::answer_quantity(int count){
    if (!set_quantity(count) || !press_and_see("A")){
        return false;
    }
    for (int c = 0; c < 150 && m_memory.menu().kind == Menu::Kind::QUANTITY; c++){
        if (m_memory.screen().waits_for_button()){
            press("B");
        }else{
            wait(4);
        }
    }
    return true;
}

Routines::Now Routines::learn(const std::string& forget){
    for (int c = 0; c < 12; c++){
        const Now now = read_on(1200);
        const Menu menu = m_memory.menu();
        if (now != Now::MENU || menu.kind != Menu::Kind::PLAIN || forget.empty()){
            return now;
        }
        if (menu.find(forget) >= 0){
            if (!pick(forget)){
                return now;
            }
            continue;
        }
        const std::string text = short_form(m_said + m_page[0] + m_page[1]);
        if (menu.find("YES") < 0 || !(holds(text, "deleteanoldermove") || holds(text, "makeroom"))){
            return now;
        }
        if (!pick("YES")){
            return now;
        }
    }
    return Now::BUSY;
}

PlayResult Routines::use_item(uint8_t item, const std::string& on, const std::string& forget){
    const int before = m_memory.count_of(item);
    const std::string name = item_name(item);
    if (!open_start_menu("ITEM") || !wait_until([&]{ return m_memory.menu().kind == Menu::Kind::LIST; }, 90)){
        return finish("The bag does not open.", true);
    }
    wait(4);
    if (!pick(name)){
        close_menus();
        return finish(name + " could not be chosen in the bag.", true);
    }
    if (wait_until([&]{ return m_memory.menu().kind == Menu::Kind::PLAIN; }, 40) && m_memory.menu().find("USE") >= 0 && !pick("USE")){
        close_menus();
        return finish(name + " could not be used.", true);
    }

    std::string problem;
    for (int c = 0; c < 8 && problem.empty(); c++){
        const Now now = learn(forget);
        if (now != Now::MENU){
            break;
        }
        const Menu menu = m_memory.menu();
        if (menu.kind == Menu::Kind::LIST){
            break;              //  Back in the bag: done.
        }
        if (menu.kind == Menu::Kind::PARTY){
            if (c > 0 && holds(short_form(m_said), "notcompatible")){
                problem = "It cannot learn that.";
                break;
            }
            const int member = find_member(on);
            if (member < 0){
                problem = on.empty() ? "Say with \"on\" which Pokemon." : "Nobody in the team is called \"" + on + "\".";
                break;
            }
            wait(4);
            if (!pick(member)){
                problem = "The Pokemon could not be chosen.";
            }
            continue;
        }
        if (menu.kind == Menu::Kind::PLAIN && is_machine(item) && menu.find("YES") >= 0 && holds(short_form(m_said + m_page[0] + m_page[1]), "teach")){
            const std::string text = short_form(m_said + m_page[0] + m_page[1]);
            if (!holds(text, "deleteanoldermove") && !holds(text, "makeroom")){
                pick("YES");
                continue;
            }
        }
        //  A question for the AI (which move goes, which move gets its PP back).
        std::string text = "The program does not answer this one.";
        const std::string asked = short_form(m_said + m_page[0] + m_page[1]);
        if (holds(asked, "deleteanoldermove") || holds(asked, "makeroom")){
            text = "To learn the move: choose [\"YES\", \"the move that goes\"]; to leave it: choose [\"NO\", \"YES\"].";
        }
        return finish(text);
    }
    if (m_memory.battle() == 0){
        close_menus();
    }
    const int after = m_memory.count_of(item);
    if (!problem.empty()){
        return finish(problem, true);
    }
    return finish(after < before ? name + " was used (" + to_string(after) + " left)." : "Done with " + name + ".");
}

bool Routines::toss(uint8_t item, int count){
    const int before = m_memory.count_of(item);
    if (!open_start_menu("ITEM") || !wait_until([&]{ return m_memory.menu().kind == Menu::Kind::LIST; }, 90)){
        return false;
    }
    wait(4);
    bool good =
        pick(item_name(item)) &&
        wait_until([&]{ return m_memory.menu().kind == Menu::Kind::PLAIN; }, 40) && pick("TOSS");
    if (good && wait_until([&]{ return m_memory.menu().kind == Menu::Kind::QUANTITY; }, 60)){
        good = answer_quantity(std::max(1, count)) && read_on(600) == Now::MENU && pick("YES");
        read_on(600);
    }
    close_menus();
    return good && m_memory.count_of(item) < before;
}

PlayResult Routines::item(const ToolInput& input){
    if (!m_memory.in_game() || m_memory.battle() != 0){
        return tool_error("In a battle use battle with \"what\": \"item\".");
    }
    const std::string what = input.word("what");
    const uint8_t item = find_item(input.text("item"), true);
    if (item == 0){
        std::string text = "\"" + input.text("item") + "\" is not in the bag. In it:";
        for (const Stack& stack : m_memory.bag()){
            text += " " + item_name(stack.item) + ",";
        }
        text.back() = '.';
        return tool_error(text);
    }
    if (!m_memory.free_to_walk() && !close_menus()){
        return finish("The bag cannot be opened now.", true);
    }
    if (what == "toss"){
        if (is_key_item(item) || (is_machine(item) && item < Items::TM01)){
            return tool_error(item_name(item) + " cannot be tossed.");
        }
        const bool good = toss(item, input.integer("count", 1, 1, 99));
        return finish(good ? "Tossed: " + to_string(m_memory.count_of(item)) + " " + item_name(item) + " left." : "It could not be tossed.", !good);
    }
    if (what == "teach" || is_machine(item)){
        const int member = find_member(input.text("on"));
        if (!is_machine(item)){
            return tool_error(item_name(item) + " teaches nothing: only TMs and HMs do.");
        }
        if (member < 0){
            return tool_error("Say with \"on\" which Pokemon learns it.");
        }
        const int move = machine_move(item);
        if (m_memory.team()[(size_t)member].knows(move)){
            return tool_error("It knows that move already.");
        }
        PlayResult result = use_item(item, input.text("on"), input.text("forget"));
        m_memory.fresh();
        const std::vector<Member> team = m_memory.team();
        if (member < (int)team.size() && team[(size_t)member].knows(move)){
            return result;
        }
        result.text += "\n" + team[(size_t)std::min<int>(member, (int)team.size() - 1)].species_name + " does not know the move (yet).";
        return result;
    }
    if (what != "use"){
        return tool_error("\"what\" is use, teach or toss.");
    }
    return use_item(item, input.text("on"), input.text("forget"));
}

PlayResult Routines::shop(const ToolInput& input){
    if (!m_memory.in_game() || m_memory.battle() != 0){
        return tool_error("Not now.");
    }
    const std::string what = input.word("what");
    const bool buys = what == "buy";
    if (!buys && what != "sell"){
        return tool_error("\"what\" is buy or sell.");
    }
    const uint8_t item = find_item(input.text("item"), !buys);
    if (item == 0){
        return tool_error("\"" + input.text("item") + (buys ? "\" is no item of this game." : "\" is not in the bag."));
    }
    if (!m_memory.free_to_walk() && !close_menus()){
        return finish("The player cannot walk now.", true);
    }
    look();
    Target target;
    if (input.has("at")){
        target = find_target(input, "at");
    }else{
        const Tile player = m_memory.player();
        int best = 100000;
        for (const Person& person : m_world.live().people){
            const int distance = std::abs(person.at.x - player.x) + std::abs(person.at.y - player.y);
            if (!person.gone && holds(short_form(person_name(m_memory.edition(), person.picture)), "clerk") && distance < best){
                best = distance;
                target.kind = Target::Kind::PERSON;
                target.person = person.number;
                target.name = "the clerk";
            }
        }
    }
    if (target.kind != Target::Kind::PERSON){
        return tool_error("There is no clerk on this map: walk_to a mart first (\"Viridian Mart\").");
    }
    const Arrival arrival = go_to(target);
    if (arrival != Arrival::THERE){
        return arrival_result(arrival, target.name);
    }
    const int before = m_memory.count_of(item);
    const int money = m_memory.money();
    const int count = input.integer("count", 1, 1, 99);
    press("A", 5, 10);
    if (read_on(900) != Now::MENU || !pick(buys ? "BUY" : "SELL")){
        return finish("This one does not trade.", true);
    }
    std::string problem;
    if (read_on(600) != Now::MENU || m_memory.menu().kind != Menu::Kind::LIST){
        problem = "The list does not open.";
    }else if (m_memory.menu().find(item_name(item)) < 0){
        problem = item_name(item) + " is not in the list: ";
        for (const std::string& entry : m_memory.menu().entries){
            problem += entry == "CANCEL" ? "" : entry + ", ";
        }
        problem.resize(problem.size() - 2);
        problem += ".";
    }else if (!pick(item_name(item)) || !wait_until([&]{ return m_memory.menu().kind == Menu::Kind::QUANTITY; }, 90)){
        problem = "It could not be chosen.";
    }else if (!answer_quantity(count) || read_on(600) != Now::MENU || !pick("YES")){
        problem = "It could not be done.";
    }else{
        read_on(600);
    }
    const std::string said = take_said();
    close_menus();
    take_said();
    const int after = m_memory.count_of(item);
    if (after != before){
        return finish(std::string(buys ? "Bought " : "Sold ") + to_string(std::abs(after - before)) + " " + item_name(item) + ": $" +
            to_string(money) + " before, $" + to_string(m_memory.money()) + " now.");
    }
    return finish((said.empty() ? "" : "The clerk said: \"" + said + "\" ") + (problem.empty() ? std::string("Nothing was traded.") : problem), true);
}

bool Routines::is_center(const MapData& map) const{
    //  (The woman in Silph Co. heals only until its president is free.)
    return map.number != Maps::SILPH_CO_9F && std::any_of(map.people.begin(), map.people.end(), [&](const Person& person){
        return short_form(person_name(m_memory.edition(), person.picture)) == "thenurse";
    });
}
std::vector<uint8_t> Routines::new_centers(){
    look();
    const Tile from = m_memory.player();
    const bool surfing = m_memory.surfing();
    const Abilities able = abilities();
    const StoryState story = m_memory.story();
    std::vector<uint8_t> ret;
    size_t first = 0;
    for (int c = 0; c < 4; c++){
        const Route route = m_world.find(from, surfing, able, {}, false, false, [&](const MapData& map, Tile){
            return is_center(map) && std::find(ret.begin(), ret.end(), map.number) == ret.end();
        });
        if (!route.found || route.hops.empty()){
            break;
        }
        //  The map in front of its door.
        const uint8_t center = route.hops.back().map;
        uint8_t town = m_memory.map();
        for (const Hop& hop : route.hops){
            town = hop.map == center ? town : hop.map;
        }
        const bool is_new = town < Maps::FIRST_ROUTE && town != m_memory.map() && !story.town(town);
        if (!is_new){
            return first > 0 && first * 4 < route.hops.size() ? std::vector<uint8_t>() : ret;
        }
        first = first == 0 ? route.hops.size() : first;
        ret.emplace_back(center);
    }
    return {};
}

PlayResult Routines::heal(const ToolInput& input){
    set_wild(input);
    if (!m_memory.in_game() || m_memory.battle() != 0){
        return tool_error("Not now.");
    }
    if (!m_memory.free_to_walk() && !close_menus()){
        return finish("The player cannot walk now.", true);
    }
    Target target;
    target.kind = Target::Kind::CENTER;
    target.leave_out = new_centers();
    const Arrival there = go_to(target);
    if (there != Arrival::THERE){
        return arrival_result(there, "the Pokemon Center");
    }
    look();
    for (const Person& person : m_world.live().people){
        if (short_form(person_name(m_memory.edition(), person.picture)) == "thenurse"){
            target.kind = Target::Kind::PERSON;
            target.person = person.number;
        }
    }
    const Arrival nurse = go_to(target);
    if (nurse != Arrival::THERE){
        return arrival_result(nurse, "the nurse");
    }
    press("A", 5, 10);
    if (read_on(900) != Now::MENU || !(pick("HEAL") || pick("YES"))){
        return finish("The nurse did not ask.", true);
    }
    read_on(1800);
    take_said();
    if (!m_memory.free_to_walk()){
        close_menus();
        take_said();
    }
    bool good = true;
    for (const Member& member : m_memory.team()){
        good = good && member.hp == member.max_hp && member.status == 0;
    }
    return finish(good ? "The team is healed. At " + place_now() + "." : "The team is not healed.", !good);
}


//
//  Moves outside of battles
//

bool Routines::use_field_move(int move){
    const std::string name = BattleBrain::move_by_number(BattleBrain::Generation::RED_BLUE_YELLOW, move).name;
    m_why.clear();
    const std::vector<Member> team = m_memory.team();
    int member = -1;
    for (size_t c = 0; c < team.size() && member < 0; c++){
        if (team[c].knows(move)){
            member = (int)c;
        }
    }
    if (member < 0){
        m_why = "nobody in the team knows " + name;
        return false;
    }
    take_said();
    if (!open_start_menu("POKeMON") || !wait_until([&]{ return m_memory.menu().kind == Menu::Kind::PARTY; }, 120)){
        m_why = "the team does not open";
        close_menus();
        return false;
    }
    wait(6);
    if (!pick(member) || !wait_until([&]{ return m_memory.menu().kind == Menu::Kind::PLAIN; }, 60) || !pick(name)){
        m_why = name + " could not be chosen";
        close_menus();
        return false;
    }
    if (move == MOVE_FLY){
        if (wait_until([&]{ return m_memory.menu().kind == Menu::Kind::FLY; }, 240)){
            return true;
        }
        read_on(600);
        m_why = take_said();
        close_menus();
        return false;
    }
    for (int c = 0; c < 3; c++){
        const Now now = read_on(900);
        if (now != Now::MENU){
            break;
        }
        //  Refused: the team is on the screen again.
        press("B", 4, 14);
    }
    const std::string said = take_said();
    look();
    bool good = true;
    switch (move){
    case MOVE_CUT:
        good = m_world.live().ground(next_tile(m_memory.player(), m_memory.facing())) != Ground::TREE;
        break;
    case MOVE_SURF:
        good = m_memory.surfing();
        break;
    case MOVE_STRENGTH:
        good = (m_memory.read8(m_memory.at().wStatusFlags1) & 0x01) != 0;
        break;
    case MOVE_FLASH:
        good = m_memory.read8(m_memory.at().wMapPalOffset) == 0;
        break;
    default:
        break;
    }
    if (!good){
        m_why = said.empty() ? name + " had no effect here." : said;
    }
    return good;
}

PlayResult Routines::fly_to(const std::string& town){
    look();
    if (!m_world.live().outside()){
        return tool_error("FLY only works outside.");
    }
    const std::string wanted = short_form(town);
    if (wanted.empty()){
        return tool_error("Say with \"to\" which town.");
    }
    if (!use_field_move(MOVE_FLY)){
        return finish("FLY could not be used: " + m_why, true);
    }
    std::string seen;
    for (int c = 0; c < 14; c++){
        const Menu menu = m_memory.menu();
        const std::string name = menu.entries.empty() ? std::string() : menu.entries[0];
        if (holds(short_form(name), wanted)){
            //  (Right after it opened, the map does not take a button yet.)
            bool flies = false;
            for (int press_number = 0; press_number < 4 && !flies; press_number++){
                press("A", 5, 30);
                flies = wait_until([&]{ return m_memory.menu().kind != Menu::Kind::FLY; }, 60, 10);
            }
            if (!flies){
                close_menus();
                return finish("The map for FLY does not take " + name + ".", true);
            }
            wait_until([&]{ return m_memory.free_to_walk(); }, 900, 10);
            wait_free(600);
            return finish("Flew to " + name + ". At " + place_now() + ".");
        }
        seen += (seen.empty() ? "" : ", ") + name;
        press("UP", 4, 22);
    }
    press("B", 5, 40);
    close_menus();
    return finish("\"" + town + "\" is not on the map for FLY (only towns that were visited): " + seen + ".", true);
}

PlayResult Routines::field_move(const ToolInput& input){
    if (!m_memory.in_game() || m_memory.battle() != 0){
        return tool_error("Not now.");
    }
    if (!m_memory.free_to_walk() && !close_menus()){
        return finish("The player cannot walk now.", true);
    }
    const std::string word = input.word("move");
    struct FieldMove{
        const char* name;
        int number;
        int badge;      //  -1: none
    };
    const FieldMove moves[] = {
        {"cut", MOVE_CUT, 1}, {"surf", MOVE_SURF, 4}, {"flash", MOVE_FLASH, 0}, {"strength", MOVE_STRENGTH, 3},
        {"fly", MOVE_FLY, 2}, {"dig", MOVE_DIG, -1}, {"teleport", MOVE_TELEPORT, -1},
    };
    for (const FieldMove& move : moves){
        if (word != move.name){
            continue;
        }
        const std::string name = BattleBrain::move_by_number(BattleBrain::Generation::RED_BLUE_YELLOW, move.number).name;
        const std::vector<Member> team = m_memory.team();
        if (move.badge >= 0 && (m_memory.badges() >> move.badge & 1) == 0){
            return tool_error(name + " needs the " + badge_name(move.badge) + " Badge.");
        }
        if (std::none_of(team.begin(), team.end(), [&](const Member& member){ return member.knows(move.number); })){
            return tool_error("Nobody in the team knows " + name + ".");
        }
        if (move.number == MOVE_FLY){
            return fly_to(input.text("to"));
        }
        if (move.number == MOVE_STRENGTH && (input.has("direction") || input.has("to_x"))){
            if (input.has("direction") && (m_memory.read8(m_memory.at().wStatusFlags1) & 0x01) == 0 && !use_field_move(MOVE_STRENGTH)){
                return finish("STRENGTH could not be used: " + m_why, true);
            }
            return push_boulder(input);
        }
        const uint8_t map = m_memory.map();
        const bool good = use_field_move(move.number);
        if (move.number == MOVE_DIG || move.number == MOVE_TELEPORT){
            wait_until([&]{ return m_memory.map() != map; }, 400, 10);
            wait_free(400);
            const bool gone = m_memory.map() != map;
            return finish(gone ? "At " + place_now() + "." : name + " did not work here. " + m_why, !gone);
        }
        return finish(good ? name + " was used. At " + place_now() + "." : name + " did not work: " + m_why, !good);
    }
    return tool_error("\"move\" is cut, surf, flash, strength, fly, dig or teleport.");
}

PlayResult Routines::elevator(const ToolInput& input){
    look();
    const uint8_t map = m_memory.map();
    if (map != Maps::CELADON_MART_ELEVATOR && map != Maps::ROCKET_HIDEOUT_ELEVATOR && map != Maps::SILPH_CO_ELEVATOR){
        return tool_error("The player is not in an elevator: walk_to it first (\"Silph Co Elevator\").");
    }
    if (!m_memory.free_to_walk() && !close_menus()){
        return finish("The player cannot walk now.", true);
    }
    look();
    Tile panel{3, 0};
    if (!m_world.live().signs.empty()){
        panel = m_world.live().signs[0].at;
    }
    const Arrival arrival = go_to_face([&]{ return panel; }, true);
    if (arrival != Arrival::THERE){
        return arrival_result(arrival, "the panel");
    }
    press("A", 5, 10);
    if (read_on(900) != Now::MENU || m_memory.menu().kind != Menu::Kind::LIST){
        return finish("The panel does not work.", true);
    }
    const std::string floor = input.text("floor");
    if (!pick(floor)){
        const std::string floors = m_memory.menu().in_words();
        close_menus();
        take_said();
        return finish("There is no floor \"" + floor + "\": " + floors + ".", true);
    }
    read_on(900);
    const Arrival out = go([&](const MapData& now, Tile){ return now.number != map; });
    return arrival_result(out, "the floor " + floor);
}

PlayResult Routines::clean_bag(const ToolInput& input){
    if (!m_memory.in_game() || m_memory.battle() != 0){
        return tool_error("Not now.");
    }
    if (!m_memory.free_to_walk() && !close_menus()){
        return finish("The bag cannot be opened now.", true);
    }
    std::vector<uint8_t> items;
    std::string problem;
    for (const std::string& name : input.words("items")){
        const uint8_t item = find_item(name, true);
        if (item == 0){
            problem += " \"" + name + "\" is not in the bag.";
        }else if (is_key_item(item) || (is_machine(item) && item < Items::TM01)){
            problem += " " + item_name(item) + " cannot be tossed.";
        }else{
            items.push_back(item);
        }
    }
    if (input.words("items").empty()){
        //  What is worth least first. (By the numbers of the items: X ACCURACY,
        //  GUARD SPEC., DIRE HIT, X ATTACK to X SPECIAL, POKe DOLL, ICE HEAL,
        //  BURN HEAL, ANTIDOTE, PARLYZ HEAL, AWAKENING, COIN, REPEL, ESCAPE
        //  ROPE, SODA POP, LEMONADE, SUPER REPEL.)
        const uint8_t order[] = {
            0x2e, 0x37, 0x3a, 0x41, 0x42, 0x43, 0x44, 0x33, 0x0d, 0x0c, 0x0b, 0x0f, 0x0e, 0x3b, 0x1e, 0x1d, 0x3d, 0x3e, 0x38,
        };
        const bool guards = (m_memory.read8(m_memory.at().wStatusFlags1) & 0x40) != 0;
        for (const uint8_t item : order){
            const bool drink = item == Items::SODA_POP || item == Items::LEMONADE;
            if (items.size() < 2 && m_memory.count_of(item) > 0 && (guards || !drink)){
                items.push_back(item);
            }
        }
        if (items.empty()){
            return tool_error("Nothing in the bag is worth so little that the program would toss it. Name \"items\", teach a TM, sell, or keep some in the PC.");
        }
    }
    std::string done;
    for (const uint8_t item : items){
        if (out_of_time()){
            break;
        }
        const int count = m_memory.count_of(item);
        if (toss(item, count)){
            done += (done.empty() ? "" : ", ") + to_string(count) + " " + item_name(item);
        }else{
            problem += " " + item_name(item) + " could not be tossed.";
        }
    }
    take_said();
    return finish(
        (done.empty() ? std::string("Nothing was tossed.") : "Tossed: " + done + ".") + problem + " The bag has " +
        to_string(m_memory.bag().size()) + " of 20 places filled.", done.empty()
    );
}


//
//  Names
//

PlayResult Routines::type_name(const ToolInput& input){
    const std::string name = input.text("name");
    if (m_memory.menu().kind == Menu::Kind::PLAIN && m_memory.menu().find("NEW NAME") >= 0){
        pick("NEW NAME");
        wait_until([&]{ return m_memory.menu().kind == Menu::Kind::NAMING; }, 120);
    }
    if (m_memory.menu().kind != Menu::Kind::NAMING){
        return finish("No name can be written now.", true);
    }
    if (name.empty() || name.size() > 10){
        return tool_error("\"name\" has 1 to 7 letters (10 for a Pokemon).");
    }
    for (const char letter : name){
        if (letter_code(letter) == 0){
            return tool_error(std::string("The game has no letter \"") + letter + "\".");
        }
    }
    const auto written = [&]{ return m_memory.screen().text(10, 2, 10); };
    for (int c = 0; c < 12 && !written().empty(); c++){
        press("B", 3, 8);
    }

    std::string so_far;
    for (const char letter : name){
        const uint8_t code = letter_code(letter);
        const auto find = [&](int& column, int& row){
            const Screen screen = m_memory.screen();
            for (row = 1; row <= 5; row++){
                for (column = 1; column <= 17; column += 2){
                    if (screen.at(column + 1, 3 + 2 * row) == code){
                        return true;
                    }
                }
            }
            return false;
        };
        int column = 0;
        int row = 0;
        if (!find(column, row)){
            press("SELECT", 4, 20);
            if (!find(column, row)){
                return finish(std::string("The letter \"") + letter + "\" is not there.", true);
            }
        }
        bool there = false;
        for (int c = 0; c < 40 && !there; c++){
            const int x = m_memory.read8(m_memory.at().wTopMenuItemX);
            const int y = m_memory.read8(m_memory.at().wCurrentMenuItem);
            if (y != row){
                press(y < row ? "DOWN" : "UP", 3, 7);
            }else if (x != column){
                press(x < column ? "RIGHT" : "LEFT", 3, 7);
            }else{
                there = true;
            }
        }
        const std::string before = written();
        press("A", 3, 10);
        if (!there || (letter != ' ' && written().size() <= before.size())){
            return finish("Only \"" + written() + "\" could be written.", true);
        }
        so_far += letter;
        if (m_memory.menu().kind != Menu::Kind::NAMING){
            break;
        }
    }
    const std::string done = written();
    if (m_memory.menu().kind == Menu::Kind::NAMING){
        press("START", 4, 20);
        if (!wait_until([&]{ return m_memory.menu().kind != Menu::Kind::NAMING; }, 120)){
            return finish("The name \"" + done + "\" was not taken.", true);
        }
    }
    read_on(900);
    return finish("The name is \"" + (done.empty() ? so_far : done) + "\".");
}


}
}
}
}
