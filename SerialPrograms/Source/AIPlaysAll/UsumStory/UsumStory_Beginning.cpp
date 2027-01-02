/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: plays the beginning of a new game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <utility>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "UsumStory_Beginning.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumStory{


namespace{

using Say = UsumRng::Console::Say;
using UsumRng::Trouble;
using Screen = FirstScreens::Screen;


//  ---- Times

//  In films and conversations.
constexpr double PRESS_EVERY_MS = 330;
constexpr int PRESS_MS = 70;
//  Between two texts it can look like walking for a moment.
constexpr double WALKS_MS = 700;
//  And so long before the program believes that nobody wants anything any more.
constexpr double WALKS_AT_THE_END_MS = 3000;
constexpr double LOOK_MS = 120;
//  Longer than the circle pad does nothing after a door (about 6 seconds, somebody found).
constexpr double GET_GOING_MS = 9000;
constexpr double DEAF_MS = 8000;
//  Nothing that the program can see has changed for so long: then it presses more than A,
//  and at last it asks.
constexpr double NUDGE_IN_BED_MS = 9000;
constexpr double NUDGE_MS = 45000;
constexpr double MORE_BUTTONS_MS = 90000;
constexpr double STILL_MS = 300000;
constexpr double STILL_BEFORE_MS = 600000;
constexpr double MODULES_EVERY_MS = 5000;
constexpr double PARTY_EVERY_MS = 2000;
constexpr double STORY_EVERY_MS = 4000;
//  For the player, and for a game that was closed.
constexpr double WAIT_FOR_PLAYER_MS = 30 * 60000.0;
constexpr double ASK_AGAIN_MS = 300000;
//  For all of it: somebody who plays it takes 15 to 20 minutes.
constexpr double LONGEST_MS = 150 * 60000.0;

//  One walk.
constexpr double EXPLORE_MS = 150000;
constexpr double TO_A_DOOR_MS = 40000;
constexpr double TO_A_SPOT_MS = 9000;
//  A step of the search of a room.
constexpr int STEP_MS = 200;
constexpr int SMALL_STEP_MS = 130;
//  So often in a row without a way, and the player has to help.
constexpr int NO_WAYS = 3;
//  And so many doors without anything that changes.
constexpr int MOST_DOORS = 12;
//  And so long.
constexpr double NO_PROGRESS_MS = 20 * 60000.0;
//  The same for the other parts. (The first screens try again and again by themselves, and
//  what they choose cannot be changed later: then the player has to help at once.)
constexpr int MOST_FAILS = 4;
constexpr int MOST_FAILS_FIRST = 1;
constexpr int MOST_FAILS_NAME = 2;
constexpr int MOST_FAILS_DOOR = 3;
//  And so often the same screen, although it went well each time.
constexpr int MOST_DONES = 5;

//  A door is a little behind the place where the player comes in, and this large.
constexpr double DOOR_BEHIND = 60;
constexpr double DOOR_RADIUS = 50;

constexpr int ZONE_COUNT = 380;
constexpr const char* MAP_FORMAT = "aiplaysall-usum-map/1";

//  The story is past the beginning from here on. (The smallest value of its counter that
//  somebody published is 560, on the second island.)
constexpr int PAST_THE_BEGINNING = 500;

//  The key for "done" on the keyboard, for a nickname that stays empty. (That of the
//  Japanese game has it in another place.)
constexpr int DONE[2] = {248, 105};
constexpr int DONE_JAPANESE[2] = {267, 212};

//  More than this is not the story, but something that counts.
constexpr size_t MOST_CHANGES = 60;


//  ---- Texts

std::string number(double value, int places = 1){
    char text[40];
    snprintf(text, sizeof(text), "%.*f", places, value);
    //  ("-0.0")
    const std::string ret = text;
    return ret.find_first_not_of("-0.") == std::string::npos ? "0" : ret;
}
std::string place_text(const Place& place){
    return "[" + number(place.x) + "," + number(place.y) + "," + number(place.z) + "]";
}
std::string hex(uint32_t value){
    char text[16];
    snprintf(text, sizeof(text), "%x", (unsigned)value);
    return text;
}
std::string json_text(const std::string& text){
    std::string ret = "\"";
    for (const char letter : text){
        if (letter == '"' || letter == '\\'){
            ret += '\\';
        }
        ret += (unsigned char)letter < 32 || (unsigned char)letter > 126 ? '?' : letter;
    }
    return ret + "\"";
}
std::string zone_text(int zone){
    const std::string name = zone_name(zone);
    return zone < 0 ? "a place that is not known" : "zone " + std::to_string(zone) + (name.empty() ? "" : " (" + name + ")");
}
const char* end_text(Walker::End end){
    switch (end){
    case Walker::End::THERE:        return "there";
    case Walker::End::OTHER_ZONE:   return "other zone";
    case Walker::End::EVENT:        return "event";
    case Walker::End::NO_WAY:       break;
    }
    return "no way";
}
bool is_word(char letter){
    return std::isalnum((unsigned char)letter) != 0 || (unsigned char)letter > 126;
}
//  Without the name of the player, and without addresses such as 192.168.1.5.
std::string without_secrets(const std::string& text, const std::string& name){
    std::string ret;
    size_t at = 0;
    while (at < text.size()){
        const bool begins = at == 0 || !is_word(text[at - 1]) || !is_word(text[at]);
        //  (A name of one letter says nothing, and would take away every "A".)
        if (begins && name.size() >= 2 && text.compare(at, name.size(), name) == 0){
            const size_t after = at + name.size();
            if (after >= text.size() || !is_word(text[after]) || !is_word(name.back())){
                ret += "(the name)";
                at = after;
                continue;
            }
        }
        if (begins && std::isdigit((unsigned char)text[at]) != 0){
            size_t end = at;
            int dots = 0;
            while (end < text.size() && (std::isdigit((unsigned char)text[end]) != 0 || (text[end] == '.' && end + 1 < text.size() && std::isdigit((unsigned char)text[end + 1]) != 0))){
                dots += text[end] == '.';
                end++;
            }
            ret += dots == 3 ? "(an address)" : text.substr(at, end - at);
            at = end;
            continue;
        }
        ret += text[at];
        at++;
    }
    return ret;
}

double turn_between(double a, double b){
    const double ret = std::abs(std::fmod(a - b, 360));
    return std::min(ret, 360 - ret);
}
constexpr double DEGREE = 3.14159265358979 / 180;
//  0 south, 90 east, 180 north.
Place beside(const Place& from, double yaw, double by){
    Place ret = from;
    ret.x = (float)(from.x + by * std::sin(yaw * DEGREE));
    ret.z = (float)(from.z + by * std::cos(yaw * DEGREE));
    return ret;
}

//  Streets, routes and towns of the first island; the rest of it are rooms.
bool outdoors(int zone){
    return zone >= 0 && zone < 35;
}


//  ---- The console, for all parts of the run

//  What the parts say goes in the file of the run too, and so does where the player is: each
//  look of World at the player comes by here.
class TellingConsole final : public UsumRng::Console{
public:
    TellingConsole(UsumRng::Console& console, std::string name, std::function<void(const std::string&)> line)
        : m_console(console)
        , m_name(std::move(name))
        , m_line(std::move(line))
        , m_started(console.now())
    {}

    virtual double now() override{ return m_console.now(); }
    virtual double real_ms() override{ return m_console.real_ms(); }
    virtual void wait(double ms) override{ m_console.wait(ms); }
    virtual void wait_exactly(double ms) override{ m_console.wait_exactly(ms); }
    virtual void press(const UsumRng::Press& what, int hold_ms) override{
        m_pad_x = what.pad_x;
        m_pad_y = what.up ? 1 : what.pad_y;
        if (m_pad_x != 0 || m_pad_y != 0){
            m_pad = {m_pad_x, m_pad_y};
        }
        m_console.press(what, hold_ms);
    }
    virtual bool find_game() override{ return m_console.find_game(); }
    virtual bool read(uint32_t address, size_t size, std::vector<uint8_t>& bytes, double& ms) override{
        const bool ret = m_console.read(address, size, bytes, ms);
        if (ret && bytes.size() == size){
            watch(bytes);
        }
        return ret;
    }
    virtual bool search(uint32_t address, uint32_t length, const std::vector<uint8_t>& what, uint32_t& found) override{
        return m_console.search(address, length, what, found);
    }
    virtual void log(const std::string& text, Say how) override{
        const std::string clean = without_secrets(text, m_name);
        m_console.log(clean, how);
        line("\"say\":" + json_text(clean) + (how == Say::BAD ? ",\"bad\":true" : ""));
    }
    virtual void count(Count what) override{ m_console.count(what); }

    //  One line of the file: the time, and what is given.
    void line(const std::string& what){
        if (m_line){
            m_line("{\"t\":" + number((m_console.now() - m_started) / 1000, 2) + "," + what + "}");
        }
    }
    //  Which way the circle pad was held last.
    std::pair<double, double> pad() const{ return m_pad; }
    //  Where the player was last in this zone.
    std::optional<Place> last_in(int zone) const{
        const auto iter = m_last.find(zone);
        return iter == m_last.end() ? std::nullopt : std::optional<Place>(iter->second);
    }

    //  Where the player went out of this zone into the next one.
    std::optional<Place> left(int zone, int next) const{
        const std::optional<Place> last = last_in(zone);
        const std::optional<Place> came = first_in(next);
        const auto before = m_before.find(zone);
        return last && came && before != m_before.end() && distance(*last, *came) < 5 ? std::optional<Place>(before->second) : last;
    }
    //  Where the player was seen first when it came into this zone.
    std::optional<Place> first_in(int zone) const{
        const auto iter = m_first.find(zone);
        return iter == m_first.end() ? std::nullopt : std::optional<Place>(iter->second);
    }

private:
    //  World::look() reads the zone in a piece of 8 bytes, and then the place and the
    //  direction of the player in one of 132.
    void watch(const std::vector<uint8_t>& bytes){
        const auto word = [&](size_t at){
            return (uint32_t)bytes[at] | (uint32_t)bytes[at + 1] << 8 | (uint32_t)bytes[at + 2] << 16 | (uint32_t)bytes[at + 3] << 24;
        };
        if (bytes.size() == 8){
            const uint32_t zone = word(4);
            m_zone = zone < (uint32_t)ZONE_COUNT ? (int)zone : -1;
            return;
        }
        if (bytes.size() != 132 || m_zone < 0){
            return;
        }
        const auto real = [&](size_t at){
            const uint32_t bits = word(at);
            float ret;
            std::memcpy(&ret, &bits, sizeof(ret));
            return ret;
        };
        const Place place{
            real(0), real(4), real(8),
            (float)(2 * std::atan2(real(120), real(128)) / DEGREE)
        };
        if (!std::isfinite(place.x) || !std::isfinite(place.y) || !std::isfinite(place.z) || !std::isfinite(place.yaw)){
            return;
        }
        if (m_zone != m_last_zone){
            m_last_zone = m_zone;
            m_first[m_zone] = place;
        }
        //  (The place can be that of the next zone already while the zone is still the old one.)
        if (const auto iter = m_last.find(m_zone); iter != m_last.end() && distance(iter->second, place) > 1){
            m_before[m_zone] = iter->second;
        }
        m_last[m_zone] = place;
        const double ms = m_console.now();
        const bool turned = turn_between(place.yaw, m_told.yaw) >= 30;
        if (
            m_zone != m_told_zone ||
            (ms - m_told_ms >= 400 && (distance(place, m_told) >= 20 || (turned && distance(place, m_told) >= 2)))
        ){
            m_told = place;
            m_told_ms = ms;
            m_told_zone = m_zone;
            line(
                "\"zone\":" + std::to_string(m_zone) + ",\"walk\":" + place_text(place) + ",\"yaw\":" + number(std::remainder(place.yaw, 360), 0) +
                ",\"pad\":[" + number(m_pad_x, 2) + "," + number(m_pad_y, 2) + "]"
            );
        }
    }

private:
    UsumRng::Console& m_console;
    const std::string m_name;
    const std::function<void(const std::string&)> m_line;
    const double m_started;
    double m_pad_x = 0;
    double m_pad_y = 0;
    std::pair<double, double> m_pad;
    int m_zone = -1;
    std::map<int, Place> m_last;
    std::map<int, Place> m_before;
    std::map<int, Place> m_first;
    int m_last_zone = -1;
    Place m_told;
    double m_told_ms = -1e9;
    int m_told_zone = -1;
};


class RealParts final : public BeginningParts{
public:
    RealParts(UsumRng::Console& console, World& world)
        : m_screens(console, world)
        , m_menus(console, world)
        , m_walker(console, world)
    {}

    virtual Screen screen() override{ return m_screens.look(); }
    virtual bool choose_language(Language language) override{ return m_screens.choose_language(language); }
    virtual bool choose_photo(int photo) override{ return m_screens.choose_photo(photo); }
    virtual bool type_name(const std::string& name) override{ return m_screens.type_name(name); }

    virtual std::optional<FieldMenus::Question> question() override{ return m_menus.question(); }
    virtual bool answer(int which) override{ return m_menus.answer(which); }
    virtual bool starter_choice_is_up() override{ return m_menus.starter_choice_is_up(); }
    virtual bool choose_starter(int which) override{ return m_menus.choose_starter(which); }
    virtual std::optional<GameOptions> options() override{ return m_menus.options(); }
    virtual bool set_options(const GameOptions& options) override{ return m_menus.set_options(options); }
    virtual bool save() override{ return m_menus.save(); }

    virtual Walker::End go_to(const Place& target, double within, double most_ms) override{ return m_walker.go_to(target, within, most_ms); }
    virtual Walker::End explore(double direction, double most_ms) override{ return m_walker.explore(direction, most_ms); }
    virtual void avoid(const Place& place, double radius) override{ m_walker.avoid(place, radius); }
    virtual void forget_avoided() override{ m_walker.forget_avoided(); }
    virtual std::optional<Place> door(int from, int to) const override{ return m_walker.door(from, to); }
    virtual Walker::End through(const Place& door, double most_ms) override{ return m_walker.through(door, most_ms); }
    virtual std::string learned() const override{ return m_walker.learned(); }
    virtual bool learn(const std::string& json) override{ return m_walker.learn(json); }

private:
    FirstScreens m_screens;
    FieldMenus m_menus;
    Walker m_walker;
};


bool same(const GameOptions& a, const GameOptions& b){
    return
        a.text_speed == b.text_speed && a.battle_effects == b.battle_effects && a.battle_style_set == b.battle_style_set && a.l_is_a == b.l_is_a;
}
std::string options_text(const GameOptions& options){
    static constexpr const char* SPEEDS[] = {"slow", "normal", "fast"};
    return
        std::string("text ") + (options.text_speed >= 0 && options.text_speed < 3 ? SPEEDS[options.text_speed] : "?") +
        ", battle effects " + (options.battle_effects ? "on" : "off") + ", battle style " + (options.battle_style_set ? "Set" : "Switch") +
        (options.l_is_a ? ", L=A" : "");
}


}   //  namespace



const char* starter_name(int starter){
    return starter == 0 ? "Rowlet" : starter == 1 ? "Litten" : starter == 2 ? "Popplio" : "another Pokemon";
}

bool name_is_typed_by_hand(Language language){
    return
        language == Language::JAPANESE || language == Language::KOREAN || language == Language::CHINESE_SIMPLIFIED ||
        language == Language::CHINESE_TRADITIONAL;
}

std::unique_ptr<BeginningParts> make_beginning_parts(UsumRng::Console& console, World& world){
    return std::make_unique<RealParts>(console, world);
}



struct Beginning::Play{
    Play(UsumRng::Console& console, const BeginningSettings& settings, BeginningTold told, MakeParts make)
        : m_settings(settings)
        , m_told(std::move(told))
        , m_make(std::move(make))
        , m_console(console, settings.name, m_told.line)
        , m_world(m_console)
        , m_map(settings.map)
    {}

    End run(){
        m_started = m_console.now();
        m_changed_ms = m_started;
        begin();
        while (true){
            try{
                if (const std::optional<End> end = go_on()){
                    return *end;
                }
            }catch (World::Gone&){
                wait_for_the_game();
            }
        }
    }
    //  {"format":..., "ground": what the walker knows, "bag": [zone, x, y, z, yaw], "first": ...}
    std::string learned() const{
        if (!m_parts){
            return m_map;
        }
        const std::string ground = m_parts->learned();
        std::string ret = std::string("{\"format\":\"") + MAP_FORMAT + "\",\"ground\":" + (ground.empty() ? "null" : ground);
        for (const auto& [name, spot] : {std::pair<const char*, const Spot*>{"bag", &m_bag_at}, std::pair<const char*, const Spot*>{"first", &m_first_at}}){
            if (spot->zone >= 0){
                ret += std::string(",\"") + name + "\":[" + std::to_string(spot->zone) + "," + number(spot->at.x) + "," + number(spot->at.y) + "," + number(spot->at.z) + "," + number(spot->at.yaw) + "]";
            }
        }
        return ret + "}";
    }


private:
    //  ---- What is known

    //  Where something was, in an earlier run or in this one.
    struct Spot{
        int zone = -1;
        Place at;
    };

    //  A way out of a room, or to another part of the street.
    struct Door{
        int to = -1;
        //  In front of it, and which way it goes out from there.
        Place at;
        double out = 0;
    };
    //  A place in a room, and to which sides of it the player has pushed.
    struct Pushed{
        Place at;
        std::array<bool, 4> tried{};
        int visits = 0;
    };
    struct Room{
        std::vector<Door> doors;
        //  Somebody sent the player back from here.
        std::vector<Place> sent_back;
        //  People that the program has talked to.
        std::vector<Place> talked;
        int walks = 0;
        bool came_back = false;

        std::vector<Pushed> spots;
        std::set<std::pair<long, long>> seen;
        //  How far a push goes. 0: not known yet.
        double step = 0;
        double longest = 0;
        //  The direction of the player, less that of the circle pad (0 down, 90 right): the
        //  camera does not always look north.
        std::optional<double> turn;
        int turned = 0;
        bool searched = false;
        int rounds = 0;
    };
    //  The hat and the bag, which Mom asks for.
    enum class Bag{
        UNKNOWN,
        NEEDED,
        HAVE,
    };

    UsumRng::Press button(const char* name) const{
        UsumRng::Press ret;
        ret.buttons = {name};
        return ret;
    }
    void changed(){ m_changed_ms = m_console.now(); }
    //  The story went on, or a new place came.
    void progress(){
        m_door_fails.clear();
        m_progress_ms = m_console.now();
        m_doors = 0;
        m_fresh = false;
    }
    void say(const std::string& text, Say how = Say::PLAIN){ m_console.log(text, how); }
    void line(const std::string& text){ m_console.line(text); }


    //  ---- The start

    void begin(){
        const std::string version = m_world.version();
        line("\"format\":\"aiplaysall-usum-story/1\",\"game\":" + json_text(version.empty() ? "unknown" : version));
        if (version.empty()){
            throw Trouble{"This is not version 1.2 of Ultra Sun or Ultra Moon, or the memory of the game is not as expected. Put the update of the game on the 3DS, and start again."};
        }
        if (!name_is_typed_by_hand(m_settings.language)){
            if (const std::string problem = problem_with_name(m_settings.name); !problem.empty()){
                throw Trouble{problem};
            }
        }
        std::string wrong;
        size_t good = 0;
        for (const World::Check& check : m_world.check()){
            if (check.ok()){
                good++;
            }else{
                wrong += (wrong.empty() ? "" : "; ") + check.what + " at " + hex(check.address) + " is " + hex(check.is);
            }
        }
        line("\"objects\":" + std::to_string(good) + ",\"wrong\":" + json_text(wrong));
        begin_parts();

        //  Is there anything to do here? Nothing was pressed yet.
        look_at_the_party();
        const std::optional<Story> story = m_world.story();
        const int counter = story ? story->counter() : 0;
        if (m_party > 1 || counter >= PAST_THE_BEGINNING || (m_party == 1 && m_first < 0)){
            throw Trouble{
                "This game is past the beginning: it has " + std::to_string(m_party) + " Pokemon, and the story is at " + std::to_string(counter) +
                ". The program did nothing. It is for a new game, until the first Pokemon."
            };
        }
        m_had_one = m_party > 0;
        say("The program plays " + version + " until you have " + starter_name(m_settings.starter) + ". Do not touch the 3DS.", Say::STEP);
    }
    void begin_parts(){
        m_parts = m_make(m_console, m_world);
        if (!m_map.empty()){
            const bool ok = read_the_map();
            line(std::string("\"map\":") + (ok ? "\"read\"" : "\"not read\""));
            say(
                ok ? "The program knows some of the way from an earlier run." : "The map of an earlier run could not be read: the program learns the way again.",
                ok ? Say::PLAIN : Say::BAD
            );
        }
    }
    bool read_the_map(){
        try{
            const JsonValue all = parse_json(m_map);
            const JsonObject& object = all.to_object_throw();
            if (object.get_string_throw("format") != MAP_FORMAT || !m_parts->learn(object.get_value_throw("ground").dump(-1))){
                return false;
            }
            const auto spot = [&](const char* name){
                Spot ret;
                const JsonArray* row = object.get_array(name);
                if (row != nullptr && row->size() == 5){
                    ret.zone = (int)(*row)[0].to_integer_throw();
                    ret.at = {(float)(*row)[1].to_double_throw(), (float)(*row)[2].to_double_throw(), (float)(*row)[3].to_double_throw(), (float)(*row)[4].to_double_throw()};
                }
                return ret;
            };
            m_bag_at = spot("bag");
            m_first_at = spot("first");
            return true;
        }catch (Exception&){
            return false;
        }catch (std::exception&){
            return false;
        }
    }
    void keep_the_map(){
        m_map = learned();
        if (m_told.map){
            m_told.map(m_map);
        }
    }

    //  The party, and the first Pokemon when it is one of the three.
    void look_at_the_party(){
        m_party_ms = m_console.now();
        m_party = 0;
        m_first = -1;
        for (uint32_t c = 0; c < 2; c++){
            std::vector<uint8_t> bytes;
            double ms = 0;
            if (!m_console.read(UsumRng::Address::PARTY + c * UsumRng::Address::PARTY_NEXT, UsumRng::POKEMON_BYTES, bytes, ms)){
                throw World::Gone();
            }
            const std::optional<UsumRng::SeenPokemon> pokemon = UsumRng::unscramble(bytes);
            if (!pokemon){
                break;
            }
            m_party++;
            if (c == 0){
                m_first = pokemon->species == 722 ? 0 : pokemon->species == 725 ? 1 : pokemon->species == 728 ? 2 : -1;
            }
        }
    }


    //  ---- One look, and what fits it

    std::optional<End> go_on(){
        if (m_console.now() - m_started > LONGEST_MS){
            throw Trouble{"The beginning took longer than " + number(LONGEST_MS / 60000, 0) + " minutes, so the program stops. Start it again, and it goes on from where the game is now."};
        }
        const Moment now = m_world.look();
        notice(now);
        if (now.doing == Doing::WALKING && now.place && now.zone >= 0){
            if (m_walks_ms < 0 || m_walks_zone != now.zone){
                m_walks_ms = m_console.now();
                m_walks_zone = now.zone;
            }
            if (m_console.now() - m_walks_ms < WALKS_MS){
                m_console.wait(LOOK_MS);
                return std::nullopt;
            }
            arrive(now);
            if (m_through_a_door){
                m_through_a_door = false;
                get_going(now);
                return std::nullopt;
            }
            return walk(now);
        }
        m_walks_ms = -1;
        if (now.doing == Doing::EVENT || now.doing == Doing::BATTLE || now.doing == Doing::UNKNOWN){
            begin_event(now);
        }
        talk(now);
        return std::nullopt;
    }

    //  What is not as it was.
    void notice(const Moment& now){
        if (now.doing != m_last.doing || now.scene != m_last.scene || now.event != m_last.event){
            changed();
            line(
                std::string("\"doing\":\"") + doing_name(now.doing) + "\",\"scene\":" + json_text(now.scene) + ",\"event\":\"" + hex(now.event) + "\"" +
                (now.place ? ",\"zone\":" + std::to_string(now.zone) + ",\"at\":" + place_text(*now.place) : "")
            );
            if (!now.scene.empty() && m_scenes.insert(now.scene).second){
                std::string modules;
                for (const std::string& name : m_world.modules()){
                    modules += (modules.empty() ? "" : " ") + name;
                }
                line("\"scene\":" + json_text(now.scene) + ",\"modules\":" + json_text(modules));
            }
        }else if (now.place && (!m_changed_place || distance(*now.place, *m_changed_place) > 30)){
            m_changed_place = now.place;
            changed();
        }
        m_last = now;
    }

    void begin_event(const Moment& now){
        if (m_in_event){
            return;
        }
        m_in_event = true;
        //  (Right behind a door it begins in a zone that the player never walked in yet.)
        m_event_zone = now.place && now.zone >= 0 ? now.zone : m_zone;
        m_event_place = now.place ? now.place : m_console.last_in(m_zone);
        m_event_by_a = m_console.now() - m_pressed_at_ms < 1800;
        m_answers = 0;
    }

    //  What changed in the story since the last time, for the file. "": nothing.
    std::string story_changes(){
        std::optional<Story> now = m_world.story();
        m_story_ms = m_console.now();
        if (!now){
            return "";
        }
        if (!m_story){
            //  Everything that is set at the start.
            std::string works;
            std::string flags;
            for (size_t c = 0; c < now->works.size(); c++){
                works += now->works[c] == 0 ? "" : (works.empty() ? "\"" : ",\"") + std::to_string(c) + "\":" + std::to_string(now->works[c]);
            }
            for (size_t c = 0; c < FLAGS; c++){
                flags += now->flag(c) ? (flags.empty() ? "" : ",") + std::to_string(c) : "";
            }
            line("\"counter\":" + std::to_string(now->counter()) + ",\"story\":{\"works\":{" + works + "},\"flags\":[" + flags + "]}");
            m_story = std::move(now);
            return "";
        }
        std::string works;
        std::string on;
        std::string off;
        size_t count = 0;
        for (size_t c = 0; c < WORKS && count < MOST_CHANGES; c++){
            if (m_story->works[c] != now->works[c]){
                works += (works.empty() ? "\"" : ",\"") + std::to_string(c) + "\":[" + std::to_string(m_story->works[c]) + "," + std::to_string(now->works[c]) + "]";
                count++;
            }
        }
        for (size_t c = 0; c < FLAGS && count < 2 * MOST_CHANGES; c++){
            if (m_story->flag(c) != now->flag(c)){
                std::string& list = now->flag(c) ? on : off;
                list += (list.empty() ? "" : ",") + std::to_string(c);
                count++;
            }
        }
        if (m_story->counter() != now->counter()){
            say("The story goes on: " + std::to_string(m_story->counter()) + " -> " + std::to_string(now->counter()) + ".", Say::GOOD);
        }
        m_story = std::move(now);
        if (works.empty() && on.empty() && off.empty()){
            return "";
        }
        return
            ",\"counter\":" + std::to_string(m_story->counter()) +
            (works.empty() ? "" : ",\"works\":{" + works + "}") +
            (on.empty() ? "" : ",\"on\":[" + on + "]") +
            (off.empty() ? "" : ",\"off\":[" + off + "]");
    }

    //  The player can walk: which zone is this, and what was it that is over now?
    void arrive(const Moment& now){
        const bool first = !m_walked;
        m_walked = true;
        if (first){
            m_first_zone = now.zone;
            (void)story_changes();
            say("The player can walk now, in " + zone_text(now.zone) + ".", Say::GOOD);
            progress();
        }
        if (now.zone != m_zone){
            if (m_zone >= 0){
                const std::optional<Place> left = m_console.left(m_zone, now.zone);
                const Place came = m_console.first_in(now.zone).value_or(*now.place);
                //  (Otherwise somebody took the player there.)
                const bool door = !m_in_event || m_event_zone == now.zone;
                line(
                    "\"from\":" + std::to_string(m_zone) + ",\"to\":" + std::to_string(now.zone) + (left ? ",\"left\":" + place_text(*left) : "") +
                    ",\"came\":" + place_text(came) + ",\"yaw\":" + number(std::remainder(came.yaw, 360), 0) + (door ? "" : ",\"event\":true")
                );
                if (door){
                    add_door(now.zone, {m_zone, came, came.yaw + 180.0});
                    if (left){
                        add_door(m_zone, {now.zone, *left, left->yaw});
                    }
                }
                say("Into " + zone_text(now.zone) + ".");
                m_no_ways = 0;
                m_through_a_door = !m_in_event;
                if (left){
                    m_left_yaw = left->yaw;
                }
                //  Back and forth, and nothing comes of it?
                m_doors++;
                if (m_visited.insert(now.zone).second){
                    progress();
                }
                keep_the_map();
            }
            m_zone = now.zone;
            changed();
        }
        if (m_in_event){
            m_in_event = false;
            const std::string changes = story_changes();
            look_at_the_party();
            line(
                "\"end\":\"event\",\"zone\":" + std::to_string(now.zone) + ",\"at\":" + place_text(*now.place) +
                (m_event_place ? ",\"began\":" + place_text(*m_event_place) + ",\"began_in\":" + std::to_string(m_event_zone) : "") +
                ",\"by_a\":" + (m_event_by_a ? "true" : "false") + ",\"party\":" + std::to_string(m_party) + changes
            );
            if (!first){
                after_an_event(now, !changes.empty());
            }
            changed();
        }
    }
    void add_door(int zone, const Door& door){
        std::vector<Door>& doors = m_rooms[zone].doors;
        for (Door& known : doors){
            if (known.to == door.to && distance(known.at, door.at) < 2 * DOOR_RADIUS){
                known = door;
                return;
            }
        }
        doors.push_back(door);
    }

    //  After a door the player walks out of it by itself, and the circle pad does nothing for
    //  some seconds. The walker would take that for walls: so first until it goes again.
    void get_going(const Moment& now){
        const double started = m_console.now();
        Place from = *now.place;
        //  The game puts the player with its back to the door. Which way that is for the circle
        //  pad: as where it came from, when the camera looks the same way here.
        const std::pair<double, double> last = m_console.pad();
        const double turn = m_left_yaw - std::atan2(last.first, -last.second) / DEGREE;
        const double yaw = m_console.first_in(now.zone).value_or(from).yaw;
        Room& room = m_rooms[now.zone];
        if (room.came_back){
            //  (That was wrong here, and the player went back: then it only waits.)
            m_console.wait(DEAF_MS);
            return;
        }
        int still = 0;
        int pushes = 0;
        while (m_console.now() - started < GET_GOING_MS){
            m_console.wait(200);
            Moment moment = m_world.look();
            if (moment.doing != Doing::WALKING || !moment.place || moment.zone != now.zone){
                return;
            }
            const bool stands = distance(from, *moment.place) < 1;
            from = *moment.place;
            if (!stands || ++still < 2){
                continue;
            }
            //  Away from the door, and later to both sides of that.
            pushes++;
            const double side = (yaw - turn + (pushes <= 8 ? 0 : pushes % 2 == 0 ? 90 : -90)) * DEGREE;
            UsumRng::Press press;
            press.pad_x = std::sin(side);
            press.pad_y = -std::cos(side);
            m_console.press(press, 150);
            m_console.wait(60);
            moment = m_world.look();
            if (moment.doing != Doing::WALKING || !moment.place || moment.zone != now.zone){
                room.came_back = moment.doing == Doing::LOADING || (moment.place && moment.zone != now.zone);
                return;
            }
            if (distance(from, *moment.place) > 4){
                line("\"goes_after\":" + number((m_console.now() - started) / 1000) + ",\"pushes\":" + std::to_string(pushes));
                return;
            }
        }
        line("\"goes_after\":null,\"pushes\":" + std::to_string(pushes));
    }

    //  What a conversation says about what to do now.
    void after_an_event(const Moment& now, bool story_moved){
        if (story_moved){
            m_no_ways = 0;
            progress();
        }
        Room& room = m_rooms[now.zone];
        if (outdoors(now.zone) || m_outside){
            //  Sent back, or only a talk: try another way.
            if (!story_moved && !m_event_by_a && m_event_place && m_event_zone == now.zone){
                room.sent_back.push_back(*m_event_place);
            }
            return;
        }
        if (m_bag == Bag::NEEDED){
            if (story_moved && (m_event_by_a || now.zone != m_mom_zone)){
                m_bag = Bag::HAVE;
                m_sent_back = 0;
                if (m_event_by_a && m_event_place){
                    m_bag_at = {m_event_zone, *m_event_place};
                    keep_the_map();
                }
                say("Something changed in the story here: that should be the hat and the bag.", Say::GOOD);
            }
            return;
        }
        if (m_event_by_a){
            return;
        }
        //  Mom in the living room, the first time; later somebody who does not let the
        //  player out.
        m_sent_back++;
        if ((m_bag == Bag::UNKNOWN && now.zone != m_first_zone) || m_sent_back >= 2){
            m_bag = Bag::NEEDED;
            m_mom_zone = now.zone;
            m_sent_back = 0;
            say("Now for the hat and the bag, in the other room.", Say::STEP);
        }
    }


    //  ---- Films, conversations and the screens before the game

    //  For when nothing seems to happen: every time another one, between the presses of A.
    bool nudge(double still){
        const double now = m_console.now();
        if (now - m_nudge_ms < 3500){
            return false;
        }
        m_nudge_ms = now;
        const int which = m_nudges++;
        if (still > MORE_BUTTONS_MS && which % 3 == 2){
            UsumRng::Press touch;
            touch.touch_x = 160;
            touch.touch_y = 120;
            m_console.press(which % 2 == 0 ? button("B") : touch, PRESS_MS);
            return true;
        }
        //  (Out of bed comes the player with the circle pad.)
        static constexpr double SIDES[4][2] = {{0, -1}, {1, 0}, {-1, 0}, {0, 1}};
        UsumRng::Press pad;
        pad.pad_x = SIDES[which % 4][0];
        pad.pad_y = SIDES[which % 4][1];
        m_console.press(pad, 500);
        return true;
    }

    void press_on(const char* name){
        const double wait = m_pressed_ms + PRESS_EVERY_MS - m_console.now();
        if (wait > 0){
            m_console.wait(wait);
        }
        m_pressed_ms = m_console.now();
        m_console.press(button(name), PRESS_MS);
    }

    void talk(const Moment& now){
        const bool field = now.scene == "FieldRo";
        const bool before_the_world = !field && !m_walked;
        if (before_the_world && m_console.now() - m_modules_ms > MODULES_EVERY_MS){
            //  In a film nothing else may change for minutes.
            m_modules_ms = m_console.now();
            std::string modules;
            for (const std::string& name : m_world.modules()){
                modules += (modules.empty() ? "" : " ") + name;
            }
            if (modules != m_modules){
                m_modules = modules;
                changed();
                line("\"modules\":" + json_text(modules));
            }
        }
        const double still = m_console.now() - m_changed_ms;
        if (still > (before_the_world ? STILL_BEFORE_MS : STILL_MS)){
            ask("Nothing has changed in the game for " + number(still / 60000, 0) + " minutes. Look at the 3DS: a film that still runs needs nothing. Does the game wait for something? Then do it by hand.");
            return;
        }
        if (now.doing == Doing::BATTLE){
            //  "Fight", and the first move.
            m_named = true;
            press_on("A");
            return;
        }
        if (now.doing == Doing::LOADING && (field || now.scene.empty()) && still < 5000){
            m_console.wait(LOOK_MS);
            return;
        }
        m_talks++;
        const bool has_one = m_chosen || m_party > 0;
        if (!field || has_one || m_talks % 8 == 0){
            const Screen screen = m_parts->screen();
            if (screen != m_screen){
                static constexpr const char* NAMES[] = {"none", "language", "photo", "keyboard", "title menu"};
                line(std::string("\"screen\":\"") + NAMES[(size_t)screen] + "\"");
                m_screen = screen;
                changed();
            }
            if (screen != Screen::NONE){
                first_screen(screen);
                return;
            }
        }
        if (has_one && m_party == 0 && m_console.now() - m_party_ms > PARTY_EVERY_MS){
            look_at_the_party();
            if (m_party > 0){
                changed();
                say(std::string("The player has the first Pokemon: ") + starter_name(m_first) + ".", Say::GOOD);
            }
        }

        if (!has_one && !before_the_world && m_parts->starter_choice_is_up()){
            choose_the_starter();
            return;
        }
        if (before_the_world && m_dones["photo"] < 2 && m_dones["name"] < 2){
            //  Only A, which is Yes to the photo and to the name: B says No. To look for the
            //  question itself took a minute on a real 2DS. (When the same screen comes back, it
            //  may be that the first answer was not chosen.)
            press_on("A");
            return;
        }
        if (const std::optional<FieldMenus::Question> question = m_parts->question()){
            //  (Perhaps the player has chosen one by hand, and this is about its nickname.)
            if (!has_one && !before_the_world){
                look_at_the_party();
            }
            //  (A list of three, before there is a Pokemon: no other question of this part
            //  has three answers.)
            if (!has_one && m_party == 0 && !before_the_world && question->answers == 3 && (now.zone < 0 || outdoors(now.zone)) && m_fails["starter"] < 2){
                choose_the_starter();
                return;
            }
            answer(*question, now, before_the_world);
            return;
        }
        if (before_the_world){
            //  Only A: B says No to the question whether the name is right.
            press_on("A");
            return;
        }

        if (now.doing == Doing::MENU){
            //  (One that was left open, or that a press of the player opened.)
            press_on(m_talks % 6 == 5 ? "A" : "B");
            return;
        }
        if (still > (m_walked ? NUDGE_MS : NUDGE_IN_BED_MS) && nudge(still)){
            return;
        }
        //  B goes on in a conversation as A does, and it says No: that is right for the
        //  question about a nickname, also when the program does not see it. And it does not
        //  choose the first Pokemon, when that choice is up and the program has not seen it yet:
        //  on a real 2DS a search for it takes 15 seconds, too long for before every press.
        const bool nickname = has_one && !m_named && m_console.now() - m_chosen_ms < 90000;
        const bool choice = !has_one && !before_the_world && (now.zone < 0 || outdoors(now.zone));
        press_on(nickname || choice ? "B" : "A");
    }

    //  After a part did its work, or did not. "what": for the file and for the count.
    bool did(const std::string& what, bool ok, const std::string& by_hand, int most = MOST_FAILS){
        line("\"did\":" + json_text(what) + ",\"ok\":" + (ok ? "true" : "false"));
        if (ok){
            m_fails[what] = 0;
            changed();
            if (++m_dones[what] >= MOST_DONES){
                m_dones[what] = 0;
                ask("The game comes back to the same screen again and again. " + by_hand);
            }
            return true;
        }
        if (++m_fails[what] >= most){
            m_fails[what] = 0;
            ask(by_hand);
        }else{
            m_console.wait(600);
        }
        return false;
    }

    bool is_gone(Screen screen){
        for (int c = 0; c < 3; c++){
            if (m_parts->screen() == screen){
                return false;
            }
            m_console.wait(300);
        }
        return true;
    }
    void first_screen(Screen screen){
        switch (screen){
        case Screen::NONE:
            return;
        case Screen::LANGUAGE:
            say(std::string("The language: ") + language_name(m_settings.language) + ".", Say::STEP);
            if (!m_parts->choose_language(m_settings.language)){
                if (is_gone(screen)){
                    line("\"did\":\"language\",\"ok\":false");
                    throw Trouble{
                        std::string("The choice of the language is over, but the game does not say that it is ") + language_name(m_settings.language) + " now. Look at the 3DS. Is it "
                        "another language: close the game without saving, and open it again. Is it the right one: start the program again, and it goes on from there."
                    };
                }
                (void)did(
                    "language", false, std::string("The program cannot choose the language. Choose ") + language_name(m_settings.language) + " by hand, and then begin the game with it.",
                    MOST_FAILS_FIRST
                );
                return;
            }
            (void)did("language", true, std::string("Choose ") + language_name(m_settings.language) + " by hand, and then begin the game with it.");
            return;
        case Screen::PHOTO:
            say("The photo of the player: number " + std::to_string(m_settings.photo + 1) + ".", Say::STEP);
            (void)did(
                "photo", m_parts->choose_photo(m_settings.photo) || is_gone(screen), "The program cannot choose the photo. Choose it by hand, and say yes. Is the keyboard for the name up already? Then type your name, and touch the key for done.", MOST_FAILS_FIRST
            );
            return;
        case Screen::KEYBOARD:
            //  (The name of the player comes before the world, and a nickname in it.)
            if (m_chosen || m_party > 0 || m_walked){
                //  A nickname after all: an empty one leaves the Pokemon its own name.
                say("The keyboard for a nickname: it stays empty.");
                UsumRng::Press done;
                const int* key = m_settings.language == Language::JAPANESE ? DONE_JAPANESE : DONE;
                done.touch_x = key[0];
                done.touch_y = key[1];
                m_console.press(done, 150);
                m_console.wait(1200);
                (void)did("nickname", m_parts->screen() != Screen::KEYBOARD, "The program cannot close the keyboard. Give the nickname that you want by hand.");
                return;
            }
            say("The name of the player.", Say::STEP);
            if (name_is_typed_by_hand(m_settings.language)){
                ask(std::string("The program does not know the keyboard of the game in ") + language_name(m_settings.language) + ". Type your name by hand, and touch the key for done.");
                return;
            }
            (void)did(
                "name", m_parts->type_name(m_settings.name) || is_gone(screen), "The program cannot type the name. Type it by hand, and touch the key for done.", MOST_FAILS_NAME
            );
            return;
        case Screen::TITLE_MENU:
            throw Trouble{
                "The game is at the menu with CONTINUE and NEW GAME. That menu comes when there is a save, and the program never begins a new game over a save. "
                "To go on with the save: choose CONTINUE by hand, and start the program when the player stands in the world. For a new game without a save: go on by "
                "hand to the choice of the language."
            };
        }
    }

    void choose_the_starter(){
        if (!m_said_choice){
            m_said_choice = true;
            say(std::string("The choice of the first Pokemon: ") + starter_name(m_settings.starter) + ".", Say::STEP);
        }
        const bool ok = m_parts->choose_starter(m_settings.starter);
        if (m_event_place && outdoors(m_event_zone)){
            m_first_at = {m_event_zone, *m_event_place};
        }
        if (ok){
            m_chosen = true;
            m_chosen_ms = m_console.now();
            m_party_ms = -1e9;
        }
        (void)did("starter", ok, std::string("The program cannot choose the first Pokemon. Choose ") + starter_name(m_settings.starter) + " by hand, and say yes.");
    }

    void answer(const FieldMenus::Question& question, const Moment& now, bool before_the_world){
        //  A nickname: No. All others of this part do not matter, or are answered with the
        //  first one (Yes to the photo and to the name).
        //  (0 answers: how many there are is not known yet.)
        const bool nickname = (m_chosen || m_party > 0) && !m_named && (question.answers == 2 || question.answers == 0);
        int which = nickname ? 1 : 0;
        //  The same question again and again wants another answer.
        if (!nickname && !before_the_world && m_answers >= 4 && question.answers != 1){
            which = m_answers % (question.answers > 0 ? question.answers : 2);
        }
        m_answers++;
        const bool ok = m_parts->answer(which);
        line(
            "\"question\":" + std::to_string(question.answers) + ",\"cursor\":" + std::to_string(question.cursor) + ",\"answer\":" + std::to_string(which) +
            ",\"ok\":" + (ok ? "true" : "false") + (now.place ? ",\"zone\":" + std::to_string(now.zone) + ",\"at\":" + place_text(*now.place) : "")
        );
        if (ok){
            m_named = m_named || nickname;
            m_question_fails = 0;
            changed();
            return;
        }
        //  The cursor is on the first answer, and B is No.
        if (++m_question_fails % 3 == 0){
            press_on(nickname ? "B" : "A");
            m_named = m_named || (nickname && m_question_fails >= 6);
        }
    }


    //  ---- The player has to help

    //  Returns when the game has moved on, by the player's hand or by itself.
    void ask(const std::string& what){
        if (!m_settings.may_ask){
            throw Trouble{what + " Then start the program again: it goes on from there."};
        }
        const double since = m_console.now();
        double said = -1e9;
        const Moment before = m_world.look();
        const Screen screen = m_parts->screen();
        (void)story_changes();
        int away = 0;
        while (true){
            const double now = m_console.now();
            if (now - since > WAIT_FOR_PLAYER_MS){
                throw Trouble{"Nobody helped for " + number(WAIT_FOR_PLAYER_MS / 60000, 0) + " minutes. " + what + " Then start the program again: it goes on from there."};
            }
            if (now - said > ASK_AGAIN_MS){
                if (said < 0){
                    line("\"asks\":" + json_text(without_secrets(what, m_settings.name)));
                    if (m_told.ask){
                        m_told.ask(what);
                    }
                }
                said = now;
                say(what + " The program waits, and goes on by itself when the game has moved on.", Say::BAD);
            }
            m_console.wait(900);
            const Moment moment = m_world.look();
            notice(moment);
            //  (The player's own look at a menu is nothing. And it has to last: two looks.)
            const bool other =
                moment.doing != Doing::MENU && moment.doing != Doing::LOADING &&
                (moment.doing != before.doing || moment.scene != before.scene || moment.event != before.event || (moment.zone >= 0 && before.zone >= 0 && moment.zone != before.zone));
            away = other ? away + 1 : 0;
            bool moved_on = away >= 2;
            if (!moved_on && screen != Screen::NONE){
                moved_on = m_parts->screen() != screen;
            }
            if (!moved_on && m_console.now() - m_story_ms > STORY_EVERY_MS){
                const std::string changes = story_changes();
                if (!changes.empty()){
                    line("\"by_hand\":true" + changes);
                    moved_on = true;
                }
            }
            if (moved_on){
                line("\"went_on\":true,\"after\":" + number((m_console.now() - since) / 1000));
                say("The game has moved on: the program plays again. Thank you.", Say::GOOD);
                m_no_ways = 0;
                m_walks_ms = -1;
                changed();
                progress();
                return;
            }
        }
    }

    void wait_for_the_game(){
        line("\"gone\":true");
        say("The game is gone: it was closed, or started again. The program waits until it is back.", Say::BAD);
        m_map = learned();
        const double since = m_console.now();
        const double since_real = m_console.real_ms();
        while (true){
            m_console.wait(2000);
            if (std::max(m_console.now() - since, m_console.real_ms() - since_real) > WAIT_FOR_PLAYER_MS){
                throw Trouble{"The game did not come back. Open it again, turn on both things in the Rosalina menu, and start the program again."};
            }
            try{
                if (m_console.find_game()){
                    m_world.forget();
                    (void)m_world.look();
                    break;
                }
            }catch (World::Gone&){
                //  (Gone again.)
            }catch (Trouble&){
                //  (An older 3DS has restarted: until the debugger of Luma3DS is on again.)
            }
        }
        say("The game is back.", Say::STEP);
        begin_parts();
        m_last = Moment();
        m_screen = Screen::NONE;
        m_walks_ms = -1;
        m_zone = -1;
        m_first_zone = -1;
        m_mom_zone = -1;
        m_walked = false;
        m_outside = false;
        m_in_event = false;
        m_story.reset();
        m_party = 0;
        m_first = -1;
        m_had_one = false;
        m_chosen = false;
        m_named = false;
        m_bag = Bag::UNKNOWN;
        m_no_ways = 0;
        m_bag_tries = 0;
        m_first_tries = 0;
        m_fails.clear();
        m_dones.clear();
        //  (The doors are where they were.)
        for (auto& [zone, room] : m_rooms){
            room.spots.clear();
            room.seen.clear();
            room.searched = false;
            room.rounds = 0;
            room.sent_back.clear();
            room.talked.clear();
            room.walks = 0;
        }
        changed();
    }


    //  ---- Walking

    std::optional<End> walk(const Moment& now){
        if (m_party > 0 || m_chosen){
            return finish(now);
        }
        if (set_the_options()){
            return std::nullopt;
        }
        Room& room = m_rooms[now.zone];
        m_parts->forget_avoided();
        if (m_doors >= MOST_DOORS){
            //  (First with fresh eyes: a wall or a door that is not there leads around in circles.)
            if (!m_fresh){
                m_fresh = true;
                m_doors = 0;
                bool forgot = false;
                for (auto& [zone, other] : m_rooms){
                    forgot |= forget_the_walls(zone);
                    other.doors.clear();
                    other.walks = 0;
                    other.came_back = false;
                }
                if (forgot){
                    return std::nullopt;
                }
            }
            ask_to_walk("The player goes back and forth, and nothing comes of it.", now.zone);
            return std::nullopt;
        }
        if (m_console.now() - m_progress_ms > NO_PROGRESS_MS){
            ask_to_walk("Nothing new has come for " + number(NO_PROGRESS_MS / 60000, 0) + " minutes.", now.zone);
            return std::nullopt;
        }
        if (outdoors(now.zone)){
            if (!m_outside){
                m_outside = true;
                say("Out of the house. Now west, and then north up the hill.", Say::STEP);
            }
            walk_to_kukui(now, room);
        }else if (m_outside){
            //  Into a house by accident.
            leave(now, room, [](int zone){ return outdoors(zone); }, 0);
        }else if (m_bag == Bag::NEEDED){
            fetch_the_bag(now, room);
        }else if (now.zone != m_mom_zone && m_mom_zone >= 0){
            //  Back to the living room.
            leave(now, room, [&](int zone){ return zone == m_mom_zone; }, 0);
        }else{
            //  Out of the bedroom (the way out is at the bottom left), and out of the house
            //  (the mat at the very bottom). Not back through the door that the player came by.
            //  (An earlier run may have found a door: any one will do for the first room.)
            const bool begins = now.zone == m_first_zone && m_bag == Bag::UNKNOWN;
            leave(now, room, [&](int zone){ return begins || outdoors(zone); }, begins && room.walks % 2 == 0 ? -30 : 0);
        }
        return std::nullopt;
    }

    bool set_the_options(){
        if (m_options_done || m_options_tries >= 3 || m_console.now() - m_options_ms < 45000){
            return false;
        }
        m_options_tries++;
        m_options_ms = m_console.now();
        const std::optional<GameOptions> is = m_parts->options();
        if (is){
            line("\"options\":" + json_text(options_text(*is)));
        }
        if (is && same(*is, m_settings.options)){
            m_options_done = true;
            say("The options are already right: " + options_text(*is) + ".");
            return true;
        }
        m_options_done = m_parts->set_options(m_settings.options);
        m_options_ms = m_console.now();
        line(std::string("\"did\":\"options\",\"ok\":") + (m_options_done ? "true" : "false"));
        if (m_options_done){
            say("The options are set: " + options_text(m_settings.options) + ".", Say::GOOD);
        }else{
            say(
                std::string("The options could not be set.") +
                (m_options_tries >= 3 ? " The program goes on without them: set them by hand later, if you want." : " The program tries it again later."),
                Say::BAD
            );
        }
        changed();
        return true;
    }

    //  What came of a walk. "aim": for the file.
    void walked(const std::string& aim, Walker::End end, const Moment& from){
        line(
            "\"went\":" + json_text(aim) + ",\"end\":\"" + end_text(end) + "\",\"zone\":" + std::to_string(from.zone) + ",\"began\":" + place_text(*from.place) +
            ",\"seconds\":" + number((m_console.now() - from.ms) / 1000)
        );
        m_walks_ms = -1;
        if (end != Walker::End::NO_WAY){
            return;
        }
        m_no_ways++;
        say("No way found " + aim + ", in " + zone_text(from.zone) + ".", Say::BAD);
        if (m_no_ways >= NO_WAYS + (can_look_closer(from.zone) ? 1 : 0)){
            m_no_ways = 0;
            keep_the_map();
            //  (Not after a walk that took all of its time: there is more to see there.)
            if (m_console.now() - from.ms < EXPLORE_MS / 2 && m_forgotten.insert(from.zone).second && forget_the_walls(from.zone)){
                return;
            }
            ask_to_walk("The program finds no way in " + zone_text(from.zone) + ".", from.zone);
        }
    }
    //  A wall can be a mistake: the circle pad did nothing for a moment, or somebody stood
    //  there. So the program learns a zone once more before it asks for help.
    bool forget_the_walls(int zone){
        try{
            JsonValue all = parse_json(m_parts->learned());
            JsonObject* zones = all.to_object_throw().get_object("zones");
            JsonObject* one = zones == nullptr ? nullptr : zones->get_object(std::to_string(zone));
            if (one == nullptr){
                return false;
            }
            (*one)["ground"] = JsonArray();
            if (!m_parts->learn(all.dump(-1))){
                return false;
            }
        }catch (Exception&){
            return false;
        }catch (std::exception&){
            return false;
        }
        line("\"forgets\":" + std::to_string(zone));
        say("The program learns the walls of " + zone_text(zone) + " again.");
        return true;
    }
    void ask_to_walk(const std::string& why, int zone){
        ask(
            why + (
                outdoors(zone) ? " Please walk a piece yourself: west along the path, and then north up the hill, until somebody talks or a new place comes." :
                m_bag == Bag::NEEDED ? " Please walk yourself: to the hat and the bag at the coat rack in the bedroom (stand in front of it and press A), and then out of the house." :
                " Please walk yourself out of this room: to the door, or to whoever wants to talk."
            )
        );
    }
    bool can_look_closer(int zone){
        return !outdoors(zone) && !m_rooms[zone].searched;
    }

    void explore(double direction, const Moment& now, Room& room){
        //  When nothing else helps: a press of A at everything that is here.
        if (m_no_ways >= NO_WAYS && can_look_closer(now.zone)){
            search(now, room);
            return;
        }
        room.walks++;
        static constexpr const char* SIDES[8] = {"to the south", "to the southeast", "to the east", "to the northeast", "to the north", "to the northwest", "to the west", "to the southwest"};
        const std::string side = SIDES[(size_t)std::lround(std::fmod(direction + 360, 360) / 45) % 8];
        walked(side, m_parts->explore(direction, EXPLORE_MS), now);
    }

    Walker::End go_through(const Door& door){
        Place place = door.at;
        place.yaw = (float)std::remainder(door.out, 360);
        const Walker::End end = m_parts->through(place, TO_A_DOOR_MS);
        return end == Walker::End::THERE || end == Walker::End::NO_WAY ? m_parts->explore(door.out, TO_A_DOOR_MS) : end;
    }
    template <typename Wanted>
    std::optional<Door> door_to(int from, const Room& room, Wanted&& wanted) const{
        //  (The walker knows exactly where it stood, and it knows those of earlier runs.)
        const auto works = [&](int to){
            const auto iter = m_door_fails.find({from, to});
            return iter == m_door_fails.end() || iter->second < MOST_FAILS_DOOR;
        };
        for (int to = 0; to < ZONE_COUNT; to++){
            if (to != from && wanted(to) && works(to)){
                if (const std::optional<Place> place = m_parts->door(from, to)){
                    return Door{to, *place, place->yaw};
                }
            }
        }
        for (const Door& door : room.doors){
            if (wanted(door.to) && works(door.to)){
                return door;
            }
        }
        return std::nullopt;
    }

    //  By a door that is known to go to such a zone, or by any that is not known.
    template <typename Wanted>
    void leave(const Moment& now, Room& room, Wanted&& wanted, double direction){
        if (m_no_ways < 2){
            if (const std::optional<Door> door = door_to(now.zone, room, wanted)){
                const Walker::End end = go_through(*door);
                int& fails = m_door_fails[{now.zone, door->to}];
                fails = end == Walker::End::OTHER_ZONE ? 0 : fails + 1;
                walked("through the door to zone " + std::to_string(door->to), end, now);
                return;
            }
        }
        for (const Door& door : room.doors){
            if (!wanted(door.to)){
                avoid(door);
            }
        }
        explore(direction, now, room);
    }
    void avoid(const Door& door){
        //  (Less far around it when there was no way: the player can stand in a corner beside it.)
        m_parts->avoid(beside(door.at, door.out, DOOR_BEHIND), DOOR_RADIUS / (1 + m_no_ways));
    }

    //  The coat rack stands at the bottom left of the bedroom. Which zone the bedroom is, is not
    //  known: a room that is not the one where Mom is.
    void fetch_the_bag(const Moment& now, Room& room){
        const auto wanted = [&](int zone){
            const auto iter = m_rooms.find(zone);
            return zone != m_mom_zone && !outdoors(zone) && (iter == m_rooms.end() || !iter->second.searched);
        };
        //  Where it was in an earlier run.
        if (m_bag_at.zone >= 0 && m_bag_at.zone != m_mom_zone && m_bag_tries < 3){
            if (now.zone != m_bag_at.zone && door_to(now.zone, room, [&](int zone){ return zone == m_bag_at.zone; })){
                leave(now, room, [&](int zone){ return zone == m_bag_at.zone; }, 135);
                return;
            }
            if (now.zone == m_bag_at.zone){
                m_bag_tries++;
                const Walker::End end = m_parts->go_to(m_bag_at.at, 15, TO_A_DOOR_MS);
                walked("to where the hat and the bag were", end == Walker::End::NO_WAY ? Walker::End::THERE : end, now);
                if (end == Walker::End::THERE || end == Walker::End::NO_WAY){
                    turn_to(m_bag_at.at.yaw, room);
                    press_at_this();
                }
                return;
            }
        }
        if (wanted(now.zone)){
            search(now, room);
            return;
        }
        //  The door of the bedroom is at the top right of the living room.
        const bool other = door_to(now.zone, room, wanted).has_value();
        if (now.zone != m_mom_zone && !other){
            //  Done here: back.
            leave(now, room, [&](int zone){ return zone == m_mom_zone; }, 0);
            return;
        }
        if (!other && room.walks > 4 && !room.searched){
            search(now, room);
            return;
        }
        leave(now, room, wanted, 135);
    }

    void walk_to_kukui(const Moment& now, Room& room){
        //  Where he came in an earlier run.
        if (m_first_at.zone >= 0 && m_first_tries < 4 && m_no_ways == 0){
            if (now.zone == m_first_at.zone){
                m_first_tries++;
                walked("to where the first Pokemon was", m_parts->go_to(m_first_at.at, 20, EXPLORE_MS), now);
                return;
            }
            const auto there = [&](int zone){ return zone == m_first_at.zone; };
            if (door_to(now.zone, room, there)){
                m_first_tries++;
                leave(now, room, there, 180);
                return;
            }
        }
        for (const Door& door : room.doors){
            avoid(door);
        }
        //  (Where somebody sent the player back, another way is tried first.)
        if (m_no_ways == 0){
            for (const Place& place : room.sent_back){
                m_parts->avoid(place, DOOR_RADIUS);
            }
        }
        if (m_no_ways >= 2 && talk_to_somebody(now, room)){
            return;
        }
        const bool at_the_house = std::any_of(room.doors.begin(), room.doors.end(), [](const Door& door){ return !outdoors(door.to); });
        if (at_the_house && room.walks == 0){
            //  Down the steps, and then along the path. (How far is a guess.)
            for (const auto& [side, far_ms] : {std::pair<double, double>{0, 4000}, std::pair<double, double>{-90, 15000}}){
                const Walker::End end = m_parts->go_to(beside(*now.place, side, side == 0 ? 250 : 900), 60, far_ms);
                line("\"went\":" + json_text(side == 0 ? "down the steps" : "west along the path") + ",\"end\":\"" + end_text(end) + "\"");
                if (end == Walker::End::EVENT || end == Walker::End::OTHER_ZONE){
                    room.walks++;
                    m_walks_ms = -1;
                    return;
                }
            }
        }
        static constexpr double SIDES[] = {180, -135, -90, 90};
        explore(SIDES[(size_t)m_no_ways % 4], now, room);
    }

    //  The nearest one that the program has not talked to here.
    bool talk_to_somebody(const Moment& now, Room& room){
        for (const Place& place : m_world.people(*now.place)){
            if (distance(place, *now.place) > 2500 || std::any_of(room.talked.begin(), room.talked.end(), [&](const Place& known){ return distance(known, place) < 50; })){
                continue;
            }
            room.talked.push_back(place);
            const Walker::End end = m_parts->go_to(place, 45, TO_A_DOOR_MS);
            line("\"went\":\"to somebody\",\"end\":\"" + std::string(end_text(end)) + "\",\"at\":" + place_text(place));
            if (end == Walker::End::THERE || end == Walker::End::NO_WAY){
                press_at_this();
            }
            m_walks_ms = -1;
            return true;
        }
        return false;
    }
    void press_at_this(){
        m_pressed_at_ms = m_console.now();
        m_console.press(button("A"), PRESS_MS);
        m_console.wait(350);
    }

    //  A short step to this side of the world. Returns how far beside it the player went, and
    //  learns from that which way the camera looks.
    std::optional<double> push(double side, Room& room){
        const double turn = room.turn.value_or(0);
        UsumRng::Press pad;
        const double angle = (side - turn) * DEGREE;
        pad.pad_x = std::sin(angle);
        pad.pad_y = -std::cos(angle);
        m_console.press(pad, room.rounds == 0 ? STEP_MS : SMALL_STEP_MS);
        m_console.wait(LOOK_MS);
        const Moment after = m_world.look();
        if (after.doing != Doing::WALKING || !after.place){
            return std::nullopt;
        }
        const double off = std::remainder(after.place->yaw - side, 360);
        room.turn = std::remainder(turn + off, 360);
        return off;
    }
    void turn_to(double side, Room& room){
        for (int c = 0; c < 3; c++){
            const std::optional<double> off = push(side, room);
            if (!off || std::abs(*off) < 20){
                return;
            }
        }
    }

    //  Goes through the room in steps, and presses A at each wall and each thing in the way. One step
    //  each time.
    void search(const Moment& now, Room& room){
        const Place here = *now.place;
        const double step = room.step > 0 ? room.step : 40;
        const auto key = [&](const Place& place){
            return std::pair<long, long>{std::lround(place.x / step), std::lround(place.z / step)};
        };
        if (room.spots.empty()){
            say("The program looks for the hat and the bag, with A at everything in this room.", Say::STEP);
            room.spots.push_back({here, {}, 0});
            room.seen.insert(key(here));
        }
        //  Bottom left first: that is where the coat rack should be.
        static constexpr double SIDES[4] = {0, -90, 90, 180};

        //  The nearest spot that has a side left.
        Pushed* spot = nullptr;
        for (Pushed& one : room.spots){
            const bool left = std::any_of(one.tried.begin(), one.tried.end(), [](bool tried){ return !tried; });
            if (left && (spot == nullptr || distance(one.at, here) < distance(spot->at, here))){
                spot = &one;
            }
        }
        if (spot == nullptr || room.spots.size() > 400){
            line("\"searched\":" + std::to_string(now.zone) + ",\"round\":" + std::to_string(room.rounds) + ",\"spots\":" + std::to_string(room.spots.size()));
            if (room.rounds++ == 0 && now.zone != m_mom_zone){
                say("Everything in this room was looked at. Now with smaller steps.");
                room.spots.clear();
                room.seen.clear();
                room.step = 0;
                room.longest = 0;
                return;
            }
            room.searched = true;
            m_no_ways = 0;
            say("Everything in this room was looked at.");
            return;
        }
        //  (The walker is not always that exact: after some tries it will do from a little farther.)
        if (distance(spot->at, here) > (spot->visits < 2 ? 0.6 : 1.5) * step){
            const Walker::End end = m_parts->go_to(spot->at, 0.35 * step, TO_A_SPOT_MS);
            if (end == Walker::End::NO_WAY || end == Walker::End::OTHER_ZONE || ++spot->visits > 3){
                spot->tried.fill(true);
            }
            return;
        }

        size_t side = 0;
        while (spot->tried[side]){
            side++;
        }
        for (const Door& door : room.doors){
            if (distance(door.at, here) < 2.2 * std::max(step, 30.0)){
                //  As long as it is not known which way the camera looks: away from the door.
                for (size_t c = 0; !room.turn && c < 4; c++){
                    if (!spot->tried[c] && turn_between(door.out + 180, SIDES[c]) <= 45){
                        side = c;
                    }
                }
                if (turn_between(door.out, SIDES[side]) < 50){
                    spot->tried[side] = true;
                    return;
                }
            }
        }
        spot->tried[side] = true;
        const std::optional<double> off = push(SIDES[side], room);
        const Moment after = m_world.look();
        if (after.doing != Doing::WALKING || !after.place || after.zone != now.zone){
            return;
        }
        const double went = distance(here, *after.place);
        if (off && std::abs(*off) > 20 && ++room.turned < 20){
            //  The player went to another side than this one: again, and then it is right.
            spot->tried[side] = false;
        }
        if (went > std::max(8.0, 0.35 * room.step)){
            if (room.step == 0){
                room.step = std::max(went, 15.0);
                room.seen.clear();
                room.seen.insert({std::lround(here.x / room.step), std::lround(here.z / room.step)});
            }
            const std::pair<long, long> at{std::lround(after.place->x / room.step), std::lround(after.place->z / room.step)};
            if (room.seen.insert(at).second){
                room.spots.push_back({*after.place, {}, 0});
            }
            //  (A shorter step ends at something.)
            room.longest = std::max(room.longest, went);
            if (went > 0.85 * room.longest){
                return;
            }
        }
        press_at_this();
    }


    //  ---- The end

    std::optional<End> finish(const Moment&){
        if (m_console.now() - m_walks_ms < WALKS_AT_THE_END_MS){
            m_console.wait(LOOK_MS);
            return std::nullopt;
        }
        look_at_the_party();
        if (m_party == 0){
            //  Not chosen after all: on with the way there.
            m_chosen = false;
            say("There is no Pokemon in the party yet.", Say::BAD);
            return std::nullopt;
        }
        End end;
        end.starter = m_first;
        (void)story_changes();
        if (!m_had_one && m_first != m_settings.starter){
            throw Trouble{
                std::string("The first Pokemon is ") + starter_name(m_first) + ", and not " + starter_name(m_settings.starter) +
                " as you wanted. Nothing was saved. Save by hand to keep it, or start the game again for another try."
            };
        }
        if (m_settings.save){
            m_walks_ms = -1;
            end.saved = m_parts->save();
            line(std::string("\"did\":\"save\",\"ok\":") + (end.saved ? "true" : "false"));
            if (!end.saved){
                if (++m_save_fails >= MOST_FAILS){
                    throw Trouble{"You have your first Pokemon, but the program cannot save. Save by hand: X, and then Y."};
                }
                m_console.wait(1500);
                return std::nullopt;
            }
        }
        end.took_ms = m_console.now() - m_started;
        keep_the_map();
        line(
            "\"over\":true,\"starter\":" + std::to_string(end.starter) + ",\"saved\":" + (end.saved ? "true" : "false") + ",\"minutes\":" +
            number(end.took_ms / 60000)
        );
        return end;
    }


private:
    const BeginningSettings m_settings;
    const BeginningTold m_told;
    const MakeParts m_make;
    TellingConsole m_console;
    World m_world;
    std::unique_ptr<BeginningParts> m_parts;
    std::string m_map;

    double m_started = 0;
    //  When something was seen last that was not so before.
    double m_changed_ms = 0;
    std::optional<Place> m_changed_place;
    double m_progress_ms = 0;
    Moment m_last;
    std::set<std::string> m_scenes;
    //  The zones of which it learned the walls a second time.
    std::set<int> m_forgotten;
    Screen m_screen = Screen::NONE;

    //  Since when the player walks, and where. -1: not now.
    double m_walks_ms = -1;
    int m_walks_zone = -1;
    bool m_walked = false;
    int m_zone = -1;
    bool m_through_a_door = false;
    double m_left_yaw = 0;
    //  So many doors since the last time that something changed.
    int m_doors = 0;
    bool m_fresh = false;
    std::set<int> m_visited;
    //  From one zone to another: so often in a row it did not go through.
    std::map<std::pair<int, int>, int> m_door_fails;
    std::map<int, Room> m_rooms;

    bool m_in_event = false;
    int m_event_zone = -1;
    std::optional<Place> m_event_place;
    //  A press of A at something made it begin.
    bool m_event_by_a = false;
    double m_pressed_at_ms = -1e9;

    std::optional<Story> m_story;
    double m_story_ms = -1e9;
    int m_party = 0;
    int m_first = -1;
    double m_party_ms = -1e9;
    //  There was a Pokemon already when the program began.
    bool m_had_one = false;
    bool m_said_choice = false;
    bool m_chosen = false;
    double m_chosen_ms = 0;
    //  The question about the nickname is over.
    bool m_named = false;
    int m_save_fails = 0;

    double m_pressed_ms = -1e9;
    double m_modules_ms = -1e9;
    std::string m_modules;
    double m_nudge_ms = -1e9;
    int m_nudges = 0;
    int m_talks = 0;
    int m_answers = 0;
    int m_question_fails = 0;
    std::map<std::string, int> m_fails;
    std::map<std::string, int> m_dones;

    bool m_options_done = false;
    int m_options_tries = 0;
    double m_options_ms = -1e9;

    //  The house.
    int m_first_zone = -1;
    int m_mom_zone = -1;
    Bag m_bag = Bag::UNKNOWN;
    int m_sent_back = 0;
    Spot m_bag_at;
    int m_bag_tries = 0;
    Spot m_first_at;
    int m_first_tries = 0;
    bool m_outside = false;
    int m_no_ways = 0;
};



Beginning::Beginning(UsumRng::Console& console, const BeginningSettings& settings, BeginningTold told, MakeParts parts)
    : m_play(std::make_unique<Play>(console, settings, std::move(told), std::move(parts)))
{}
Beginning::~Beginning() = default;
Beginning::End Beginning::run(){ return m_play->run(); }
std::string Beginning::learned() const{ return m_play->learned(); }


}
}
}
