/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: writes down where the player walks
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "UsumStory_Recorder.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumStory{


namespace{

using Say = UsumRng::Console::Say;

//  A step that is worth a line, and a turn.
constexpr double MOVED = 2;
constexpr double TURNED = 20;
constexpr double WALK_EVERY_MS = 500;
constexpr double LOOK_EVERY_MS = 250;
//  The same in a conversation or a menu, where the buttons are looked at all the time.
constexpr double LOOK_IN_EVENT_MS = 500;
//  And while the player walks.
constexpr double BUTTONS_EVERY_MS = 30;
//  The player walks again when this long nothing else went on.
constexpr double WALKS_AGAIN_MS = 600;
constexpr double FLAG_EVERY_MS = 2000;
constexpr double KEYBOARD_EVERY_MS = 1000;
//  More than this is not the story, but something that counts.
constexpr size_t MOST_CHANGES = 60;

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
//  Only letters that need nothing in JSON.
std::string plain(const std::string& text){
    std::string ret;
    for (const char letter : text){
        ret += letter == '"' || letter == '\\' || (unsigned char)letter < 32 || (unsigned char)letter > 126 ? '?' : letter;
    }
    return ret;
}
double turn_between(double a, double b){
    const double ret = std::abs(std::fmod(a - b, 360));
    return std::min(ret, 360 - ret);
}
std::string side_text(double east, double south){
    std::string ret;
    if (std::abs(east) >= 1){
        ret += std::to_string(std::lround(std::abs(east))) + (east > 0 ? " to the east" : " to the west");
    }
    if (std::abs(south) >= 1){
        ret += (ret.empty() ? "" : " and ") + std::to_string(std::lround(std::abs(south))) + (south > 0 ? " to the south" : " to the north");
    }
    return ret.empty() ? "right here" : ret;
}
std::string yaw_text(double yaw){
    static constexpr const char* SIDES[8] = {"south", "southeast", "east", "northeast", "north", "northwest", "west", "southwest"};
    return SIDES[(size_t)std::lround((yaw < 0 ? yaw + 360 : yaw) / 45) % 8];
}
std::string zone_text(int zone){
    const std::string name = zone_name(zone);
    return zone < 0 ? "a place that is not known" : "zone " + std::to_string(zone) + (name.empty() ? "" : " (" + name + ")");
}


}   //  namespace



std::vector<std::string> look_at_the_story(UsumRng::Console& console){
    std::vector<std::string> ret;
    World world(console);
    try{
        const std::string version = world.version();
        ret.emplace_back("Story: " + (version.empty() ? std::string("the version is not 1.2, or not one that is known.") : "the game is " + version + "."));
        size_t good = 0;
        std::string wrong;
        const std::vector<World::Check> checks = world.check();
        for (const World::Check& check : checks){
            if (check.ok()){
                good++;
            }else{
                wrong += " " + check.what + " at " + hex(check.address) + " is " + hex(check.is) + " and not " + hex(check.should) + ".";
            }
        }
        ret.emplace_back("Objects: " + std::to_string(good) + " of " + std::to_string(checks.size()) + " as expected." + (wrong.empty() ? "" : " Not:" + wrong));
        std::string modules;
        for (const std::string& name : world.modules()){
            modules += (modules.empty() ? "" : ", ") + plain(name);
        }
        ret.emplace_back("Loaded: " + (modules.empty() ? std::string("nothing that is known") : modules) + ".");

        const Moment now = world.look();
        ret.emplace_back(
            std::string("Now: ") + doing_name(now.doing) + ", scene " + (now.scene.empty() ? "none" : plain(now.scene)) + ", event " +
            hex(now.event) + "."
        );
        if (now.place){
            ret.emplace_back(
                "The player stands in " + zone_text(now.zone) + " at " + number(now.place->x) + ", " + number(now.place->y) + ", " +
                number(now.place->z) + ", and looks " + yaw_text(now.place->yaw) + " (" + number(now.place->yaw, 0) + ")."
            );
            const std::optional<Goal> goal = world.goal();
            ret.emplace_back(
                goal ? "The flag of the Rotom Dex: map " + std::to_string(goal->map) + ", " + number(goal->x, 0) + ", " + number(goal->z, 0) + ": " +
                    side_text(goal->x - now.place->x, goal->z - now.place->z) + " (only right outdoors)."
                    : std::string("The flag of the Rotom Dex: none to be seen.")
            );
            const std::vector<Place> people = world.people(*now.place);
            std::string text;
            for (size_t c = 0; c < std::min<size_t>(people.size(), 4); c++){
                text += (c == 0 ? ": " : ", ") + std::to_string(std::lround(distance(people[c], *now.place)));
            }
            ret.emplace_back("Others near the player: " + std::to_string(people.size()) + (text.empty() ? "" : ", this far" + text) + ".");
        }

        //  How fast it goes, with as much at a time as the program will need.
        std::vector<double> took;
        std::vector<uint8_t> bytes;
        double ms = 0;
        for (int c = 0; c < 60; c++){
            const double before = console.real_ms();
            if (!console.read(UsumRng::Address::PARTY, 132, bytes, ms)){
                throw World::Gone();
            }
            took.push_back(console.real_ms() - before);
        }
        double all = 0;
        for (const double one : took){
            all += one;
        }
        std::sort(took.begin(), took.end());
        ret.emplace_back(
            "One after the other: " + std::to_string(std::lround(1000 * (double)took.size() / std::max(all, 1.0))) + " readings a second, half of them within " +
            number(took[took.size() / 2]) + " ms, the slowest " + number(took.back()) + " ms."
        );

        const std::optional<Held> held = world.held();
        ret.emplace_back(
            held ? "The buttons and the circle pad can be read (pad " + number(held->x, 2) + ", " + number(held->y, 2) + ")."
                 : std::string("The buttons cannot be read.")
        );

        if (const std::optional<Story> story = world.story()){
            static constexpr std::pair<size_t, const char*> RIDES[] = {
                {4073, "Ride Pager"}, {4074, "Tauros"}, {4075, "Stoutland"}, {4076, "Machamp"}, {4077, "Mudsdale"}, {4078, "Lapras"},
                {4079, "Sharpedo"}, {4080, "Charizard"},
            };
            std::string rides;
            for (const auto& [flag, name] : RIDES){
                if (story->flag(flag)){
                    rides += (rides.empty() ? "" : ", ") + std::string(name);
                }
            }
            const size_t set = (size_t)std::count_if(story->works.begin(), story->works.end(), [](uint16_t value){ return value != 0; });
            size_t flags = 0;
            for (size_t c = 0; c < FLAGS; c++){
                flags += story->flag(c);
            }
            ret.emplace_back(
                "The story: counter " + std::to_string(story->counter()) + ", stamps " + hex(story->stamps) + ", rides: " +
                (rides.empty() ? "none" : rides) + ". " + std::to_string(set) + " of " + std::to_string(WORKS) + " counters and " +
                std::to_string(flags) + " of " + std::to_string(FLAGS) + " flags are set."
            );
        }else{
            ret.emplace_back("The story: its counters and flags are not where they should be.");
        }

        if (now.doing == Doing::BATTLE){
            const std::optional<Battle> battle = world.battle();
            std::string text;
            if (battle){
                for (const std::vector<Fighter>* side : {&battle->mine, &battle->others}){
                    for (const Fighter& fighter : *side){
                        text += (text.empty() ? "" : "; ") + std::string(side == &battle->mine ? "mine " : "the other ") + "number " +
                            std::to_string(fighter.species) + ", level " + std::to_string(fighter.level) + ", HP " + std::to_string(fighter.hp) +
                            " of " + std::to_string(fighter.most_hp);
                    }
                }
            }
            ret.emplace_back("The battle: " + (text.empty() ? std::string("cannot be read") : text) + ".");
        }

        //  A question that is open: which answer the cursor is on is not known yet.
        if (now.doing == Doing::EVENT){
            for (const bool list : {true, false}){
                double search_ms = 0;
                const std::optional<uint32_t> found = list ? world.find_list(search_ms) : world.find_text(search_ms);
                ret.emplace_back(
                    std::string(list ? "A list of answers: " : "A text: ") + (found ? "at " + hex(*found) : "not found") + ", after " +
                    number(search_ms / 1000) + " seconds."
                );
                if (found){
                    ret.emplace_back("Its numbers: " + world.numbers_of(*found, 1024));
                }
            }
        }
    }catch (World::Gone&){
        ret.emplace_back("The game was closed or started again meanwhile, or the connection was lost.");
    }
    return ret;
}


Recorder::Recorder(UsumRng::Console& console, std::function<void(const std::string&)> write)
    : m_console(console)
    , m_world(console)
    , m_write(std::move(write))
{}

void Recorder::line(const std::string& what){
    m_totals.lines++;
    m_write("{" + what + "}");
}
std::string Recorder::time() const{
    return "\"t\":" + number((m_console.now() - m_started) / 1000, 2);
}

bool Recorder::begin(const std::string& program){
    m_started = m_console.now();
    const std::string version = m_world.version();
    bool ok = true;
    for (const World::Check& check : m_world.check()){
        if (!check.ok()){
            ok = false;
            m_console.log(
                "Not as expected in the memory: " + check.what + " at " + hex(check.address) + " is " + hex(check.is) + " and not " + hex(check.should) + ".",
                Say::BAD
            );
        }
    }
    if (!ok){
        m_console.log("Is the game version 1.2, and is the save loaded with the player in the world?", Say::BAD);
        return false;
    }
    m_last = m_world.look();
    line(
        "\"format\":\"aiplaysall-usum-walk/1\",\"program\":\"" + plain(program) + "\",\"game\":\"" + (version.empty() ? "unknown" : version) +
        "\",\"zone\":" + std::to_string(m_last.zone)
    );
    if (m_last.doing == Doing::WALKING){
        m_console.log("Recording. You are in " + where() + ".", Say::STEP);
    }else{
        m_console.log("Recording. The player does not walk yet: it begins by itself when the save is loaded and the player can walk.", Say::STEP);
    }
    return true;
}

//  Where the story is when the player can walk for the first time: everything that is set.
void Recorder::write_the_story(){
    m_story = m_world.story();
    if (!m_story){
        return;
    }
    std::string works;
    for (size_t c = 0; c < m_story->works.size(); c++){
        if (m_story->works[c] != 0){
            works += (works.empty() ? "" : ",") + ("\"" + std::to_string(c)) + "\":" + std::to_string(m_story->works[c]);
        }
    }
    std::string flags;
    for (size_t c = 0; c < FLAGS; c++){
        if (m_story->flag(c)){
            flags += (flags.empty() ? "" : ",") + std::to_string(c);
        }
    }
    line(
        time() + ",\"counter\":" + std::to_string(m_story->counter()) + ",\"story\":{\"stamps\":" + std::to_string(m_story->stamps) + ",\"works\":{" + works +
        "},\"flags\":[" + flags + "]}"
    );
}

std::string Recorder::where() const{
    return zone_text(m_last.zone >= 0 ? m_last.zone : m_zone);
}

void Recorder::walk_to_all_sides(){
    struct Side{
        const char* name;
        double x;
        double y;
    };
    for (const Side& side : {Side{"up", 0, 1}, Side{"right", 1, 0}, Side{"down", 0, -1}, Side{"left", -1, 0}}){
        const Moment before = m_world.look();
        if (before.doing != Doing::WALKING || !before.place){
            m_console.log("The player does not stand in the world now, so the steps to all sides are left out.", Say::BAD);
            return;
        }
        UsumRng::Press press;
        press.pad_x = side.x;
        press.pad_y = side.y;
        m_console.press(press, 1000);
        m_console.wait(400);
        const Moment after = m_world.look();
        if (!after.place || after.zone != before.zone){
            m_console.log("The steps to all sides ended: the player is at another place.", Say::BAD);
            return;
        }
        const double went = distance(*before.place, *after.place);
        line(
            time() + ",\"test\":\"" + side.name + "\",\"ms\":1000,\"from\":" + place_text(*before.place) + ",\"to\":" + place_text(*after.place) +
            ",\"yaw\":" + number(after.place->yaw, 0)
        );
        m_console.log(
            std::string("The circle pad ") + side.name + " for a second: " + number(went) + " far, looking " + yaw_text(after.place->yaw) + ".",
            went < MOVED ? Say::BAD : Say::PLAIN
        );
        m_last = after;
    }
}


//  ---- What the player holds

void Recorder::look_at_the_buttons(){
    if (!m_buttons_work){
        return;
    }
    const std::optional<Held> held = m_world.held();
    if (!held){
        m_buttons_work = false;
        m_console.log("The buttons cannot be read, so the answers to questions are not in the file.", Say::BAD);
        line(time() + ",\"buttons\":false");
        return;
    }
    const Held before = m_held.value_or(Held());
    m_held = held;
    //  (HOME and the circle pad are no answers.)
    for (const std::string& button : pressed(before.buttons, held->buttons)){
        line(time() + ",\"press\":\"" + button + "\"");
    }
    if (held->touch_x < 0 || before.touch_x >= 0){
        return;
    }
    if (m_console.now() - m_keyboard_ms > KEYBOARD_EVERY_MS){
        const std::vector<std::string> modules = m_world.modules();
        m_keyboard = std::find(modules.begin(), modules.end(), "StrInput") != modules.end();
        m_keyboard_ms = m_console.now();
    }
    if (!m_keyboard){
        line(time() + ",\"touch\":[" + std::to_string(held->touch_x) + "," + std::to_string(held->touch_y) + "]");
    }
}


//  ---- The story

std::string Recorder::story_changes(){
    std::optional<Story> now = m_world.story();
    if (!now){
        return "";
    }
    std::string works;
    std::string on;
    std::string off;
    if (m_story){
        size_t count = 0;
        for (size_t c = 0; c < WORKS && count < MOST_CHANGES; c++){
            if (m_story->works[c] != now->works[c]){
                works += (works.empty() ? "" : ",") + ("\"" + std::to_string(c)) + "\":[" + std::to_string(m_story->works[c]) + "," + std::to_string(now->works[c]) + "]";
                count++;
            }
        }
        count = 0;
        for (size_t c = 0; c < FLAGS && count < MOST_CHANGES; c++){
            if (m_story->flag(c) != now->flag(c)){
                std::string& list = now->flag(c) ? on : off;
                list += (list.empty() ? "" : ",") + std::to_string(c);
                count++;
            }
        }
        if (m_story->counter() != now->counter()){
            m_console.log("The story goes on: " + std::to_string(m_story->counter()) + " -> " + std::to_string(now->counter()) + ".", Say::GOOD);
        }
        if (m_story->stamps != now->stamps){
            works += (works.empty() ? "" : ",") + ("\"stamps\":[" + std::to_string(m_story->stamps)) + "," + std::to_string(now->stamps) + "]";
            m_console.log("A new stamp in the Trainer Passport.", Say::GOOD);
        }
    }
    m_story = std::move(now);
    return
        (works.empty() ? "" : ",\"works\":{" + works + "}") +
        (on.empty() ? "" : ",\"on\":[" + on + "]") +
        (off.empty() ? "" : ",\"off\":[" + off + "]");
}

std::string Recorder::battle_text() const{
    std::string ret;
    for (const std::map<int, int>* side : {&m_mine, &m_others}){
        ret += std::string(",\"") + (side == &m_mine ? "mine" : "others") + "\":[";
        bool first = true;
        for (const auto& [species, level] : *side){
            ret += (first ? "[" : ",[") + std::to_string(species) + "," + std::to_string(level) + "]";
            first = false;
        }
        ret += "]";
    }
    return ret;
}


//  ---- One look

void Recorder::walked(const Moment& now){
    const Place& place = *now.place;
    const Held held = m_held.value_or(Held());
    const auto write = [&]{
        line(
            time() + ",\"zone\":" + std::to_string(now.zone) + ",\"walk\":" + place_text(place) + ",\"yaw\":" + number(place.yaw, 0) +
            (m_held ? ",\"pad\":[" + number(held.x, 2) + "," + number(held.y, 2) + "]" : "")
        );
        m_written = place;
        m_written_ms = now.ms;
        m_written_held = held;
    };

    if (now.zone != m_zone){
        if (m_zone >= 0){
            m_totals.doors++;
            line(
                time() + ",\"from\":" + std::to_string(m_zone) + ",\"to\":" + std::to_string(now.zone) + ",\"left\":" + place_text(m_zone_place) +
                ",\"came\":" + place_text(place)
            );
            m_console.log("Into " + zone_text(now.zone) + ".", Say::PLAIN);
        }
        m_zone = now.zone;
        write();
        m_moved = false;
    }else if (!m_written){
        write();
    }else{
        const double went = distance(*m_written, place);
        const bool pad_changed = std::hypot(held.x - m_written_held.x, held.y - m_written_held.y) > 0.3;
        if (went >= MOVED && (now.ms - m_written_ms >= WALK_EVERY_MS || turn_between(m_written->yaw, place.yaw) >= TURNED || pad_changed)){
            m_totals.walked += went;
            write();
            m_moved = true;
        }else if (went >= MOVED){
            m_moved = true;
        }else if (m_moved && distance(m_zone_place, place) < 0.5){
            //  Stands still: that is where the walk ended.
            if (went > 0.1){
                m_totals.walked += went;
                write();
            }
            m_moved = false;
        }
    }
    m_zone_place = place;
}

void Recorder::begin_something(const Moment& now){
    m_something = now.doing;
    m_something_ms = now.ms;
    m_lost = false;
    m_mine.clear();
    m_others.clear();
    std::string text = time() + ",\"begin\":\"" + doing_name(now.doing) + "\",\"event\":\"" + hex(now.event) + "\",\"scene\":\"" + plain(now.scene) + "\"";
    if (m_zone >= 0){
        text += ",\"zone\":" + std::to_string(m_zone) + ",\"at\":" + place_text(m_zone_place) + ",\"yaw\":" + number(now.place ? now.place->yaw : m_last.place ? m_last.place->yaw : 0, 0);
    }
    if (now.doing == Doing::EVENT && now.place){
        text += ",\"near\":[";
        const std::vector<Place> people = m_world.people(*now.place);
        for (size_t c = 0; c < std::min<size_t>(people.size(), 3); c++){
            text += (c == 0 ? "" : ",") + place_text(people[c]);
        }
        text += "]";
    }
    line(text);
}

void Recorder::end_something(const Moment& now){
    std::string text = time() + ",\"end\":\"" + doing_name(m_something) + "\",\"seconds\":" + number((now.ms - m_something_ms) / 1000);
    if (m_something == Doing::BATTLE){
        m_totals.battles++;
        text += battle_text() + ",\"lost\":" + (m_lost ? "true" : "false");
        std::string who;
        for (const auto& [species, level] : m_others){
            who += (who.empty() ? "" : ", ") + ("number " + std::to_string(species)) + " at level " + std::to_string(level);
        }
        m_console.log("A battle" + (who.empty() ? std::string() : " with " + who) + (m_lost ? ": lost." : "."), Say::PLAIN);
    }else if (m_something == Doing::EVENT){
        m_totals.events++;
    }
    line(text + story_changes());
    m_something = Doing::WALKING;
}

double Recorder::step(){
    look_at_the_buttons();
    const Moment now = m_world.look();
    m_lost |= now.lost;

    if (now.doing == Doing::WALKING && now.place){
        if (m_something != Doing::WALKING){
            //  (Between two texts it can look like walking for a moment.)
            if (m_walks_ms < 0){
                m_walks_ms = now.ms;
            }
            if (now.ms - m_walks_ms >= WALKS_AGAIN_MS){
                end_something(now);
                m_written.reset();
            }
        }
        if (m_something == Doing::WALKING){
            //  (Also after a reset: the save can be another one.)
            if (!m_story){
                write_the_story();
            }
            walked(now);
            if (now.ms - m_goal_ms >= FLAG_EVERY_MS){
                m_goal_ms = now.ms;
                const std::optional<Goal> goal = m_world.goal();
                if (goal && goal != m_goal){
                    line(
                        time() + ",\"flag\":[" + number(goal->x, 0) + "," + number(goal->z, 0) + "],\"map\":" + std::to_string(goal->map)
                    );
                    m_goal = goal;
                }
            }
        }
    }else{
        m_walks_ms = -1;
        const bool something = now.doing == Doing::EVENT || now.doing == Doing::MENU || now.doing == Doing::BATTLE;
        //  A battle in the middle of a conversation is one of its own.
        if (something && (m_something == Doing::WALKING || (now.doing == Doing::BATTLE) != (m_something == Doing::BATTLE))){
            if (m_something != Doing::WALKING){
                end_something(now);
            }
            begin_something(now);
        }
        if (now.doing == Doing::BATTLE){
            if (const std::optional<Battle> battle = m_world.battle()){
                for (const Fighter& fighter : battle->mine){
                    m_mine[fighter.species] = std::max(m_mine[fighter.species], fighter.level);
                }
                //  (Alone in front: the second one of a trainer only waits.)
                if (!battle->others.empty()){
                    const Fighter& fighter = battle->others.front();
                    m_others[fighter.species] = std::max(m_others[fighter.species], fighter.level);
                }
            }
        }
    }
    m_last = now;

    //  A press in a conversation is short: look at it as often as the 3DS allows.
    if (now.doing == Doing::EVENT || now.doing == Doing::MENU){
        const double until = m_console.now() + LOOK_IN_EVENT_MS;
        while (m_buttons_work && m_console.now() < until){
            look_at_the_buttons();
            m_console.wait(5);
        }
        return m_buttons_work ? 0 : LOOK_EVERY_MS;
    }
    //  Who talks first? A press just before a conversation says that it was the player.
    if (now.doing == Doing::WALKING){
        while (m_buttons_work && m_console.now() + BUTTONS_EVERY_MS < now.ms + LOOK_EVERY_MS){
            m_console.wait(BUTTONS_EVERY_MS);
            look_at_the_buttons();
        }
    }
    return std::max(LOOK_EVERY_MS - (m_console.now() - now.ms), 0.0);
}

void Recorder::was_away(){
    line(time() + ",\"away\":true");
    m_world.forget();
    m_something = Doing::WALKING;
    m_walks_ms = -1;
    m_written.reset();
    m_zone = -1;
    m_held.reset();
    m_story.reset();
    m_goal.reset();
}

void Recorder::end(){
    line(
        time() + ",\"over\":true,\"walked\":" + number(m_totals.walked, 0) + ",\"doors\":" + std::to_string(m_totals.doors) + ",\"events\":" +
        std::to_string(m_totals.events) + ",\"battles\":" + std::to_string(m_totals.battles)
    );
}


}
}
}
