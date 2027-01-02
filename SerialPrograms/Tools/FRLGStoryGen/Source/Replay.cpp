/*  FRLG Story Generator: plays a generated story of a Hoenn game and checks it
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <vector>
#include "Replay.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{

using Wait = EmeraldWorld::Wait;
using Walk = EmeraldWorld::Walk;
using Event = EmeraldWorld::Event;
using Place = EmeraldWorld::Place;
using Direction = EmeraldWorld::Direction;


namespace{

std::string upper(std::string text){
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c){ return static_cast<char>(std::toupper(c)); });
    return text;
}
std::string lower(std::string text){
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c){ return static_cast<char>(std::tolower(c)); });
    return text;
}
std::vector<std::string> split(const std::string& text){
    std::vector<std::string> out;
    for (size_t at = 0; at < text.size();){
        size_t end = std::min(text.find(',', at), text.size());
        out.push_back(text.substr(at, end - at));
        at = end + 1;
    }
    return out;
}
std::string text_of(const Json& object, const char* key){
    const Json* x = object.get(key);
    return x != nullptr && x->is_string() ? x->as_string() : std::string();
}
int int_of(const Json& object, const char* key){
    const Json* x = object.get(key);
    return x == nullptr || x->is_null() ? 0 : static_cast<int>(x->as_int());
}
Place place_of(const Json& list){
    Place out;
    out.map = list.items().at(0).as_string();
    out.x = static_cast<int>(list.items().at(1).as_int());
    out.y = static_cast<int>(list.items().at(2).as_int());
    out.facing = list.items().size() > 3 && list.items()[3].is_string()
        ? EmeraldWorld::direction_from_name(upper(list.items()[3].as_string())) : EmeraldWorld::NO_DIRECTION;
    return out;
}
std::string short_map(const std::string& map){
    return map.compare(0, 4, "MAP_") == 0 ? map.substr(4) : map;
}
std::string name(const Place& place){
    std::string out = short_map(place.map) + " " + std::to_string(place.x) + "," + std::to_string(place.y);
    if (place.facing != EmeraldWorld::NO_DIRECTION){
        out += std::string(" ") + EmeraldWorld::direction_name(place.facing);
    }
    return out;
}
//  The first words of a text, in one line.
std::string words(const std::string& text, size_t longest = 70){
    std::string out;
    for (size_t i = 0; i < text.size(); i++){
        if (text[i] == '\\' && i + 1 < text.size()){
            out += ' ';
            i++;
        }else{
            out += text[i];
        }
    }
    return out.size() > longest ? out.substr(0, longest) + "..." : out;
}


//  The POKeNAV in the scene of MATCH CALL (OpenPokenavForTutorial): only MATCH
//  CALL opens, and B leaves only after a call. src/pokenav_menu_handler.c
//  HandleMainMenuInputTutorial, ...EndTutorial; src/pokenav_match_call_list.c
//  CB2_HandleMatchCallInput, CB2_HandleMatchCallOptionsInput.
class PokenavTutorial{
public:
    //  True when the POKeNAV closes.
    bool press(const std::string& key){
        switch (m_at){
        case At::MENU:
            //  sMenuItems of POKENAV_MENU_TYPE_UNLOCK_MC: map, condition, match call, off
            if (key == "DOWN" || key == "UP"){
                m_line = (m_line + (key == "DOWN" ? 1 : 3)) % 4;
            }else if (key == "A" && m_line == 2){
                m_at = At::NAMES;
            }else if (m_called && (key == "B" || (key == "A" && m_line == 3))){
                return true;
            }
            break;
        case At::NAMES:
            if (key == "A"){
                m_at = At::OPTIONS;
                m_option = 0;
            }else if (key == "B" && m_called){
                m_at = At::MENU;
            }
            break;
        case At::OPTIONS:
            if (key == "DOWN" || key == "UP"){
                m_option = std::clamp(m_option + (key == "DOWN" ? 1 : -1), 0, 1);
            }else if (key == "A" && m_option == 0){
                m_called = true;
                m_at = At::CALL;
            }else{
                m_at = At::NAMES;
            }
            break;
        case At::CALL:
            if (key == "A" || key == "B"){
                m_at = At::NAMES;
            }
            break;
        }
        return false;
    }
private:
    enum class At{ MENU, NAMES, OPTIONS, CALL };
    At m_at = At::MENU;
    int m_line = 0;
    int m_option = 0;
    bool m_called = false;
};


struct Difference{
    bool error = true;          //  false: worth a look
    std::string segment;
    int step = 0;
    std::string type;
    std::string label;
    std::string at;
    std::string text;
    std::string script;

    std::string key() const{
        return segment + "|" + std::to_string(step) + "|" + at + "|" + text;
    }
};


class StoryPlayer{
public:
    StoryPlayer(EmeraldWorld& world, const Json& story, const std::string& variant)
        : m_world(world)
        , m_variant(upper(variant))
    {
        const Json* mine = story.get(m_variant);
        if (mine == nullptr){
            throw std::runtime_error("The story has no " + m_variant);
        }
        if (m_world.game() != game_of_variant(m_variant)){
            throw std::runtime_error("The world is not the game of " + m_variant);
        }
        m_segments = mine->get("segments");
        m_legs = mine->get("legs");
        m_world.new_game();
        take_events();
        m_world.take_frames();
    }

    //  Plays all, or up to a step.
    void play(const std::string& until = "", int until_step = 0);

    bool strict = false;            //  throw at the first error
    bool trace = false;
    std::string from;               //  trace from here on
    std::vector<Difference> differences;
    std::map<std::string, int> notes;       //  things not played, how often
    int steps = 0;
    int tiles = 0;
    int battles = 0;

private:
    void play_step(const Json& step, const Json* next);
    void walk_leg(const Json& leg, const Json* next);
    bool walk_tile(const Json& leg, Direction direction, const std::string& kind, bool last, const Json* next);
    void press_a(const std::string& what);
    struct Scene{
        int asked = 0;
        bool words = false;
        bool battle = false;
        bool healed = false;
    };
    Scene scene(int min_ms, int max_ms, const std::string& answers, bool stop_at_battle, const Json* next);
    void battle(const Json& step);
    void heal(const Json& step);
    bool ask_nurse();
    void grind(const Json& step);
    void teach(const Json& step);
    void press(const Json& step);
    void save(const Json& step);

    void check_place(const Json& expected);
    void check_start(const Json& expected);
    void check_healed(const Json& step);
    void nothing_open(const char* why);
    std::string read_on();
    std::vector<Event> take_events();
    void fight();
    std::string in_the_way(Direction direction);
    const EmeraldWorld::Object* wanderer(int x, int y) const;
    void difference(bool error, const std::string& text, const std::string& script = "");
    void say(const std::string& text);
    bool traced() const{ return trace && m_reached_from; }

private:
    EmeraldWorld& m_world;
    std::string m_variant;
    const Json* m_segments = nullptr;
    const Json* m_legs = nullptr;

    std::string m_segment;
    int m_step = 0;
    std::string m_type;
    std::string m_label;
    bool m_reached_from = true;

    bool m_battled_on_way = false;
    bool m_battled_on_approach = false;
    bool m_asks_later = false;
    bool m_scene_before = false;            //  the step before played a scene to its end
    bool m_healed = false;                  //  a script healed the party, the story did not say so yet
    //  What the program knows by itself of the player: the way they face
    //  (Story::facing) and if it knows the tile (Story::at). A scene, a warp
    //  and a trainer who comes up make it forget.
    Direction m_facing = EmeraldWorld::NO_DIRECTION;
    bool m_knows_tile = false;
    void place_unknown(){
        m_facing = EmeraldWorld::NO_DIRECTION;
        m_knows_tile = false;
    }
    //  Scripts that started since the last step that had one.
    std::vector<Event> m_scenes;
    std::set<std::string> m_seen_by;        //  trainers named on this leg
    std::string m_last_battle;
    std::string m_last_seen;
    std::unique_ptr<PokenavTutorial> m_pokenav;
};


void StoryPlayer::difference(bool error, const std::string& text, const std::string& script){
    Difference out;
    out.error = error;
    out.segment = m_segment;
    out.step = m_step;
    out.type = m_type;
    out.label = m_label;
    out.at = name(m_world.place());
    out.text = text;
    out.script = script;
    if (strict && error){
        throw std::runtime_error(m_variant + " " + m_segment + " step " + std::to_string(m_step) + " (" + m_type + " " + m_label +
            ") at " + out.at + ": " + text + (script.empty() ? "" : " [" + script + "]"));
    }
    if (traced()){
        std::printf("      %s %s\n", error ? "ERROR" : "NOTE ", text.c_str());
    }
    differences.push_back(std::move(out));
}
void StoryPlayer::say(const std::string& text){
    if (traced()){
        std::printf("      %s\n", text.c_str());
    }
}

//  Everything the world tells goes through here once.
std::vector<Event> StoryPlayer::take_events(){
    std::vector<Event> out = m_world.take_events();
    for (const Event& event : out){
        switch (event.kind){
        case Event::Kind::PROBLEM:
            difference(true, "the model of the game does not know this: " + event.text, event.script);
            break;
        case Event::Kind::NOT_MODELLED:
        case Event::Kind::RANDOM:
            notes[event.text]++;
            break;
        case Event::Kind::BATTLE:
            battles++;
            m_last_battle = event.text;
            break;
        case Event::Kind::HEAL:
            m_healed = true;
            break;
        default:
            break;
        }
        if (traced()){
            static const char* const KINDS[] = {
                "scene", "talk", "warp from", "onto the next map", "seen by", "may be seen by", "battle", "battle over",
                "question", "healed", "item", "Pokemon", "floor", "random", "not modelled", "PROBLEM",
            };
            std::printf("      %s: %s%s%s%s at %s\n", KINDS[static_cast<size_t>(event.kind)], words(event.text, 110).c_str(),
                event.script.empty() ? "" : " [", event.script.c_str(), event.script.empty() ? "" : "]", name(event.at).c_str());
        }
    }
    return out;
}

//  A battle is always won here.
void StoryPlayer::fight(){
    m_world.battle_result(true);
    m_world.take_frames();
}

//  Text and whatever else is open, away with B. Returns what was more than
//  text, or "".
std::string StoryPlayer::read_on(){
    std::string more;
    for (int guard = 0; guard < 1000 && m_world.wait() != Wait::NONE; guard++){
        switch (m_world.wait()){
        case Wait::TEXT:        m_world.advance(); break;
        case Wait::QUESTION:
            more = "a question: \"" + words(m_world.text()) + "\"";
            m_world.answer(false);
            break;
        case Wait::CHOICE:
            more = "a list: \"" + words(m_world.text()) + "\"";
            if (!m_world.choose(-1)){
                m_world.choose(0);
            }
            break;
        case Wait::BATTLE:
            more = "a battle: " + m_world.battle_name();
            fight();
            break;
        case Wait::SCREEN:
            more = "the screen " + m_world.screen();
            m_world.close_screen(-1);
            break;
        case Wait::NONE:        break;
        }
        for (Event& event : take_events()){
            if (event.kind == Event::Kind::SCENE){
                m_scenes.push_back(std::move(event));
            }
        }
    }
    m_world.take_frames();
    return more;
}

//  A step that needs the player free to walk.
void StoryPlayer::nothing_open(const char* why){
    if (m_world.wait() == Wait::NONE && m_scenes.empty()){
        return;
    }
    //  A script that only sets a variable: the player walks on.
    if (m_world.wait() == Wait::NONE && std::all_of(m_scenes.begin(), m_scenes.end(), [](const Event& scene){ return scene.at_once; })){
        say("a script that is over at once: " + m_scenes.back().script);
        m_scenes.clear();
        return;
    }
    std::string script = m_scenes.empty() ? m_world.script_label() : m_scenes.back().script;
    if (m_world.wait() == Wait::TEXT && m_scenes.empty()){
        const std::string text = std::string("the text of the step before is still on ") + why + ": \"" + words(m_world.text()) + "\"";
        const bool trainer = m_battled_on_way || m_type == "WALK";
        const std::string more = read_on();
        difference(!more.empty() && !(trainer && more.compare(0, 9, "a battle:") == 0),
            text + (more.empty() ? "" : ", and then comes " + more), script);
    }else if (!m_scenes.empty() && m_scenes.back().text == "after a number of steps"){
        say("a call on the way: read on");
    }else{
        const Wait wait = m_world.wait();
        std::string what = m_scenes.empty() ? "something still waits " : "a scene that the story does not have plays ";
        what += why;
        what += wait == Wait::NONE ? "" : wait == Wait::BATTLE ? ": a battle (" + m_world.battle_name() + ")" :
            wait == Wait::SCREEN ? ": the screen " + m_world.screen() : ": \"" + words(m_world.text()) + "\"";
        difference(true, what, script);
    }
    read_on();
    m_scenes.clear();
}

void StoryPlayer::check_place(const Json& expected){
    if (!expected.is_array()){
        return;
    }
    const Place want = place_of(expected);
    const Place here = m_world.place();
    if (want.map == here.map && want.x == here.x && want.y == here.y){
        if (want.facing == here.facing || want.facing == EmeraldWorld::NO_DIRECTION){
            return;
        }
        //  The first press of the next walk goes by it: half a step longer when
        //  the player has to turn.
        difference(true, std::string("the player looks ") + EmeraldWorld::direction_name(here.facing) +
            " here, the story says " + EmeraldWorld::direction_name(want.facing));
        return;
    }
    difference(true, "the story has the player on " + name(want) + ", in the game it is " + name(here));
    m_world.teleport(want);
    read_on();
    m_scenes.clear();
}

//  The start of a walk. The program goes by what it saw last; the way the story
//  has the player face counts only when it knows nothing (walk_leg() of
//  PokemonRSE_AutoStoryWalk.cpp): after a scene, a warp, a load.
void StoryPlayer::check_start(const Json& expected){
    Place want = place_of(expected);
    const Place here = m_world.place();
    if (want.map != here.map || want.x != here.x || want.y != here.y){
        check_place(expected);
        return;
    }
    if (m_facing == EmeraldWorld::NO_DIRECTION && !m_knows_tile){
        check_place(expected);
    }else if (m_facing != EmeraldWorld::NO_DIRECTION && m_facing != here.facing){
        difference(true, std::string("the player looks ") + EmeraldWorld::direction_name(here.facing) +
            " here, the program still thinks " + EmeraldWorld::direction_name(m_facing));
    }
}

//  The program counts the PP that its moves have left, and starts again where
//  the story says that the party is healed: at a nurse, after a scene that is
//  marked so (CUTSCENE, p4 & 2). A script between two scenes counts for the
//  scene after it.
void StoryPlayer::check_healed(const Json& step){
    const std::string type = text_of(step, "type");
    if (type == "HEAL" || type == "GRIND"){
        m_healed = false;
    }else if (type == "CUTSCENE" || type == "SAVE"){
        const bool says = type == "CUTSCENE" && (int_of(step, "p4") & 2) != 0;
        if (says != m_healed){
            difference(true, says ? "the story has the party healed in this scene, no script does it"
                                  : "a script heals the party, the story does not say so");
        }
        m_healed = false;
    }
}

std::string StoryPlayer::in_the_way(Direction direction){
    const Place here = m_world.place();
    int x = here.x + EmeraldWorld::dx(direction);
    int y = here.y + EmeraldWorld::dy(direction);
    for (const EmeraldWorld::Object& object : m_world.objects()){
        if (object.x == x && object.y == y){
            return "someone stands on " + std::to_string(x) + "," + std::to_string(y) + ": object " + std::to_string(object.local_id) +
                " " + object.graphics + " [" + m_world.code().label_at(object.script) + "]";
        }
    }
    if (x < 0 || y < 0 || x >= m_world.width() || y >= m_world.height()){
        return "the edge of the map";
    }
    return "tile " + std::to_string(x) + "," + std::to_string(y) + ": collision " + std::to_string(m_world.collision_at(x, y)) +
        ", elevation " + std::to_string(m_world.elevation_at(x, y)) + " (from " + std::to_string(m_world.elevation()) + "), " +
        m_world.code().name_of("MB_", m_world.behavior_at(x, y));
}


//  Someone on this tile who does not stay there.
const EmeraldWorld::Object* StoryPlayer::wanderer(int x, int y) const{
    for (const EmeraldWorld::Object& object : m_world.objects()){
        if (object.x == x && object.y == y){
            const std::string type = m_world.code().name_of("MOVEMENT_TYPE_", object.movement_type);
            return type.find("_WANDER_") != std::string::npos || type.find("_WALK_") != std::string::npos ? &object : nullptr;
        }
    }
    return nullptr;
}


//  One tile of a run. False when the rest of the leg cannot be played.
bool StoryPlayer::walk_tile(const Json& leg, Direction direction, const std::string& kind, bool last, const Json* next){
    const std::string end = text_of(leg, "end");
    const Place before = m_world.place();
    Place want = before;
    int far = kind == "JUMP" ? 2 : 1;
    want.x += far * EmeraldWorld::dx(direction);
    want.y += far * EmeraldWorld::dy(direction);
    want.facing = direction;
    const std::string way = std::string(" ") + EmeraldWorld::direction_name(direction) + " from " + name(before);

    const Json* runs = leg.get("run");
    if (runs != nullptr && runs->is_bool() && runs->as_bool() && !m_world.can_run()){
        difference(true, "the story runs here, the game lets the player only walk");
    }
    std::string blocked = in_the_way(direction);
    if (const EmeraldWorld::Object* walker = wanderer(want.x, want.y)){
        //  The program waits, or goes around them (Walker::walk_around).
        difference(false, "someone who walks around starts on " + std::to_string(want.x) + "," + std::to_string(want.y) + ": " +
            walker->graphics, m_world.code().label_at(walker->script));
        //  Out of the way here: one tile aside.
        for (int side = EmeraldWorld::SOUTH; side <= EmeraldWorld::EAST; side++){
            const int x = want.x + EmeraldWorld::dx(side);
            const int y = want.y + EmeraldWorld::dy(side);
            if (EmeraldWorld::dx(side) * EmeraldWorld::dx(direction) + EmeraldWorld::dy(side) * EmeraldWorld::dy(direction) == 0 &&
                m_world.collision_at(x, y) == 0
            ){
                m_world.move_object(walker->local_id, x, y);
                break;
            }
        }
    }
    const Walk result = m_world.walk(direction);
    m_world.take_frames();
    tiles += far;
    bool connected = false;
    bool seen = false;
    Place arrived = m_world.place();
    bool scene_here = false;
    for (const Event& event : take_events()){
        switch (event.kind){
        case Event::Kind::CONNECTION:
            connected = true;
            break;
        case Event::Kind::SCENE:
            if (!scene_here && result != Walk::WARPED){
                arrived = event.at;
            }
            scene_here = true;
            m_scenes.push_back(event);
            break;
        case Event::Kind::TRAINER:
            seen = true;
            m_last_seen = event.text;
            if (kind != "CHECKED_TRAINER" && kind != "APPROACH" && !(last && next != nullptr && text_of(*next, "type") == "BATTLE")){
                difference(true, event.text + " sees the player, the story does not think so", event.script);
            }
            break;
        case Event::Kind::MAY_SEE:
            seen = true;
            if (kind != "CHECKED_TRAINER" && kind != "APPROACH" && m_seen_by.insert(event.text).second){
                difference(false, event.text + " turns around and may see the player here, the story does not say so", event.script);
            }
            break;
        case Event::Kind::FLOOR:
            if (!(last && end == "WARP_STEP")){
                difference(true, event.text, event.script);
            }
            break;
        default:
            break;
        }
    }

    const bool warp_here = last && end == "WARP_STEP";
    if (result == Walk::BUSY){
        difference(true, "the player cannot walk" + way + ": something is open", m_world.script_label());
        read_on();
        return false;
    }
    if (result == Walk::WARPED){
        if (warp_here){
            return true;
        }
        difference(true, "a warp to " + name(m_world.place()) + " that the story does not have," + way);
        m_world.teleport(want);
        return !last;
    }
    if (result == Walk::BUMPED || result == Walk::PUSHED){
        difference(true, std::string(result == Walk::PUSHED ? "a boulder" : "blocked") + way + ": " + blocked);
        if (want.x < 0 || want.y < 0 || want.x >= m_world.width() || want.y >= m_world.height()){
            return false;
        }
        m_world.teleport(want);
        take_events();
        return !warp_here;
    }
    if ((result == Walk::JUMPED) != (kind == "JUMP")){
        difference(true, std::string(result == Walk::JUMPED ? "a ledge that the story does not have," : "no ledge here,") + way);
    }
    if (!connected && (arrived.map != want.map || arrived.x != want.x || arrived.y != want.y)){
        difference(true, "one step" + way + " ends on " + name(arrived));
        if (m_world.idle()){
            m_world.teleport(want);
        }
    }
    if (warp_here){
        difference(true, "no warp on the last step" + way);
        return false;
    }
    //  (With turning_trainers_see they had their battle on an earlier walk.)
    if (kind == "CHECKED_TRAINER" && !seen && !scene_here && !m_world.turning_trainers_see){
        if (m_world.seen_by_other_rule()){
            say("a trainer sees the player here in a European edition");
        }else{
            difference(false, "the story expects a trainer's look here, nobody sees the player");
        }
    }
    //  (The program looks for a battle after every jump.)
    if (m_world.wild_pokemon_at(m_world.place().x, m_world.place().y) && kind == "WALK" &&
        m_seen_by.insert("wild " + m_world.place().map).second
    ){
        difference(false, "wild Pokemon can come on this tile, the story walks here without a look");
    }
    return true;
}

//  walk_leg() of PokemonRSE_AutoStoryWalk.cpp.
void StoryPlayer::walk_leg(const Json& leg, const Json* next){
    nothing_open("at the start of a walk");
    //  RunKind::BACK: away from a trainer who turns around, to where they see
    //  the player first. If they did on the way to them (RunKind::APPROACH),
    //  the player is somewhere on this line already.
    int done = 0;
    if (m_battled_on_approach && leg.get("runs")->items().size() == 1 && leg.get("runs")->items()[0].items()[2].as_string() == "BACK"){
        const Json& run = leg.get("runs")->items()[0];
        const Direction away = EmeraldWorld::direction_from_name(upper(run.items()[0].as_string()));
        const Place begin = place_of(*leg.get("start"));
        const Place at = m_world.place();
        for (int i = 1; i <= static_cast<int>(run.items()[1].as_int()); i++){
            if (at.map == begin.map && at.x == begin.x + i * EmeraldWorld::dx(away) && at.y == begin.y + i * EmeraldWorld::dy(away)){
                done = i;
            }
        }
    }
    if (done == 0){
        check_start(*leg.get("start"));
    }
    //  In the dark the program walks a step at a time and watches the lit
    //  circle; it stops at every step when the rest of the picture is lit too.
    const Json* dark = leg.get("dark");
    if ((dark != nullptr && dark->truthy()) != (m_world.light_radius() < 200)){
        difference(true, std::string("the story takes it for ") + (m_world.light_radius() < 200 ? "light" : "dark") +
            " here, the circle of light has a radius of " + std::to_string(m_world.light_radius()) + " (200: all of the screen)");
    }
    m_battled_on_way = false;
    m_battled_on_approach = false;
    m_seen_by.clear();
    const std::string end = text_of(leg, "end");
    const std::string next_type = next == nullptr ? std::string() : text_of(*next, "type");
    say("walk " + text_of(leg, "name") + " from " + name(m_world.place()));

    const std::vector<Json>& runs = leg.get("runs")->items();
    for (size_t r = 0; r < runs.size(); r++){
        const Direction direction = EmeraldWorld::direction_from_name(upper(runs[r].items()[0].as_string()));
        const int count = static_cast<int>(runs[r].items()[1].as_int());
        const std::string kind = runs[r].items()[2].as_string();
        if (kind == "SPIN" || kind == "SURF" || kind == "DISMOUNT"){
            difference(true, "a walk of the kind " + kind + ", which the program does not play in this game");
        }
        for (int i = done; i < count; i++){
            const bool last = r + 1 == runs.size() && i + 1 == count;
            if (!walk_tile(leg, direction, kind, last, next)){
                m_scenes.clear();
                place_unknown();
                return;
            }
            //  (Whoever came at the end of a CHECKED_TRAINER run turned them.)
            m_facing = last && end == "STOP" && kind == "CHECKED_TRAINER" ? EmeraldWorld::NO_DIRECTION : direction;
            m_knows_tile = true;
            const bool open = m_world.wait() != Wait::NONE || !m_scenes.empty();
            if (!open || (last && end != "STOP" && end != "INTERACT")){
                continue;               //  a trigger or a warp at the end: for the next step
            }
            if (!m_scenes.empty()){
                if (last && next_type == "CUTSCENE"){
                    difference(false, "a scene starts at the end of a walk that does not say so", m_scenes.back().script);
                    return;
                }
                nothing_open("on the way");
                continue;
            }
            //  A trainer.
            if (last && next_type == "BATTLE"){
                return;
            }
            if (!m_world.turning_trainers_see && kind != "APPROACH"){
                difference(false, "a trainer who looks here all the time: " + m_last_seen + ", the story has no battle step");
            }
            read_on();
            m_battled_on_way = true;
            m_facing = EmeraldWorld::NO_DIRECTION;
            say("fought on the way: " + m_last_battle);
            if (kind == "APPROACH"){
                m_battled_on_approach = true;
                return;
            }
            if (!m_scenes.empty()){
                nothing_open("after a battle on the way");
            }
        }
    }

    if (end != "STOP" && end != "INTERACT"){
        place_unknown();
    }
    if (end == "WARP_PUSH"){
        const Direction push = EmeraldWorld::direction_from_name(upper(text_of(leg, "push")));
        const std::string blocked = in_the_way(push);
        const Place before = m_world.place();
        const Walk result = m_world.walk(push);
        m_world.take_frames();
        for (Event& event : take_events()){
            if (event.kind == Event::Kind::SCENE){
                m_scenes.push_back(std::move(event));
            }
        }
        if (result != Walk::WARPED){
            difference(true, std::string("no warp ") + EmeraldWorld::direction_name(push) + " from " + name(before) + ": " +
                (result == Walk::BUMPED ? blocked : result == Walk::MOVED ? "a step to " + name(m_world.place()) : "something else is on"));
            return;
        }
    }
    if (end == "WARP_PUSH" || end == "WARP_STEP"){
        const std::string to = text_of(leg, "warp_to");
        const std::string map = m_world.place().map;
        if (!to.empty() && to != map){
            difference(true, "the warp goes to " + short_map(map) + ", the story says " + short_map(to));
        }
        return;
    }
    if (end == "TRIGGER"){
        if (m_scenes.empty() && m_world.wait() == Wait::NONE){
            difference(true, "nothing starts on the last tile, the story has a trigger here");
        }
        return;
    }
    if (end == "INTERACT"){
        const Direction face = EmeraldWorld::direction_from_name(upper(text_of(leg, "face")));
        if (face != EmeraldWorld::NO_DIRECTION && m_world.place().facing != face){
            m_world.face(face);
            take_events();
        }
        m_facing = face;
        //  Not a talk: A right away, the scene after it reads on.
        if (next != nullptr && next_type != "TALK" && next_type != "TALK_YES" && next_type != "TALK_NO" && next_type != "HEAL" &&
            next_type != "WALK" && !(next_type == "BATTLE" && m_battled_on_approach)
        ){
            press_a("at the end of the walk");
        }
    }
}

void StoryPlayer::press_a(const std::string& what){
    const bool answered = m_world.press_a();
    take_events();
    if (!answered){
        difference(true, "nobody and nothing answers A " + what + ": " + in_the_way(m_world.place().facing));
    }
}


//  play_scene() of PokemonRSE_AutoStoryScenes.cpp: B through the text, the
//  answers in order (the last one again for the rest, NO without a list), until
//  START opens the menu. It goes on without the menu when nothing moves for 15
//  seconds after min_time, or after the longest time the story gives.
StoryPlayer::Scene StoryPlayer::scene(
    int min_ms, int max_ms, const std::string& answers, bool stop_at_battle, const Json* next
){
    const std::vector<std::string> list = split(answers);
    const bool clock = lower(m_label).find("set the clock") != std::string::npos;
    const std::string next_type = next == nullptr ? std::string() : text_of(*next, "type");
    Scene out;
    std::string first_script = m_scenes.empty() ? m_world.script_label() : m_scenes.back().script;
    m_scenes.clear();
    double seconds = 0;
    bool left = false;
    for (int guard = 0; guard < 2000; guard++){
        //  What came before this point without a text box.
        const std::vector<EmeraldWorld::Still> stills = m_world.stills();
        const int frames = m_world.take_frames();
        for (const EmeraldWorld::Still& still : stills){
            const bool more = still.from + still.frames < frames || m_world.wait() != Wait::NONE;
            const double begins = seconds + still.from / 60.0;
            const double lasts = still.frames / 60.0;
            if (more && lasts > 1.0){
                char text[120];
                std::snprintf(text, sizeof(text), "still for %.1f s, about %.0f s into the scene", lasts, begins);
                say(text);
            }
            if (more && !left && lasts > 15.0 && begins + lasts > min_ms / 1000.0){
                left = true;
                char text[200];
                std::snprintf(text, sizeof(text), "nothing moves for %.1f s about %.0f s into the scene, and then it goes on: "
                    "the program takes it for over (min_time %d ms)", lasts, begins, min_ms);
                difference(true, text, m_world.script_label());
            }
        }
        seconds += frames / 60.0;

        m_scene_before = true;
        const Wait wait = m_world.wait();
        if (wait == Wait::NONE){
            break;
        }
        if (wait == Wait::TEXT){
            //  FAST prints a letter a frame; a press takes 0.4 s.
            out.words = true;
            seconds += static_cast<double>(m_world.text().size()) / 60.0 / std::max(1, m_world.text_page() + m_world.text_presses()) + 0.4;
            m_world.advance();
        }else if (wait == Wait::QUESTION){
            out.words = true;
            const std::string answer = list.empty() ? "NO" : list[std::min<size_t>(static_cast<size_t>(out.asked), list.size() - 1)];
            out.asked++;
            if (static_cast<size_t>(out.asked) > list.size()){
                difference(!list.empty() || m_type != "TALK", "a question the story does not list, answered " + answer + ": \"" +
                    words(m_world.text(), 200) + "\"", m_world.script_label());
            }
            m_world.answer(answer == "YES");
            seconds += 0.7;
        }else if (wait == Wait::CHOICE){
            if (next_type == "PRESS" || next_type == "WAIT"){
                break;                  //  The next steps press the buttons.
            }
            difference(true, "a list that the story does not know: \"" + words(m_world.text()) + "\"", m_world.script_label());
            if (!m_world.choose(-1)){
                m_world.choose(0);
            }
        }else if (wait == Wait::BATTLE){
            out.battle = true;
            if (stop_at_battle){
                break;
            }
            if (m_world.battle().kind != EmeraldWorld::Battle::Kind::TUTORIAL){
                difference(true, "a battle in the scene that the story does not have: " + m_world.battle_name(), m_world.script_label());
            }
            fight();
        }else{
            if (m_world.screen() == "WALL_CLOCK" && clock){
                //  A sets the time, then "Is this the correct time?": src/wall_clock.c
                out.asked++;
                if (list.empty() || list[0] != "YES"){
                    difference(true, "the clock asks \"Is this the correct time?\" until YES, the story answers " + answers);
                }
            }else{
                if (next_type == "PRESS" || next_type == "WAIT"){
                    break;
                }
                difference(true, "the screen " + m_world.screen() + " opens, the story does not know it", m_world.script_label());
            }
            m_world.close_screen(-1);
        }
        for (const Event& event : take_events()){
            out.healed = out.healed || event.kind == Event::Kind::HEAL;
        }
    }
    //  The program goes on with the next step then, in the middle of it.
    const int longest = std::max(max_ms, min_ms + 5000);
    if (seconds * 1000 > longest){
        char text[120];
        std::snprintf(text, sizeof(text), "the scene takes about %.0f s, the program waits %d s at most", seconds, longest / 1000);
        difference(true, text, first_script);
    }
    if (static_cast<size_t>(out.asked) < list.size() && !out.battle && list.size() > 1){
        difference(true, "the story has " + std::to_string(list.size()) + " answers (" + answers + "), the game asked " +
            std::to_string(out.asked) + " questions", first_script);
    }else if (out.asked == 0 && list.size() == 1 && !m_asks_later){
        difference(true, "the story has an answer (" + answers + "), the game asked nothing", first_script);
    }
    say("scene of about " + std::to_string(static_cast<int>(seconds)) + " s, " + std::to_string(out.asked) + " questions");
    return out;
}


//  wait_and_fight()
void StoryPlayer::battle(const Json& step){
    m_scenes.clear();
    double seconds = m_world.take_frames() / 60.0;
    for (int guard = 0; guard < 1000 && m_world.wait() != Wait::BATTLE; guard++){
        if (m_world.wait() == Wait::NONE){
            if (m_battled_on_way){
                say("fought on the way already");
            }else{
                difference(true, "no battle starts");
            }
            return;
        }
        if (m_world.wait() == Wait::TEXT){
            seconds += static_cast<double>(m_world.text().size()) / 60.0 / std::max(1, m_world.text_page() + m_world.text_presses()) + 0.4;
            m_world.advance();
        }else{
            difference(true, "something else than words before the battle: \"" + words(m_world.text()) + "\"", m_world.script_label());
            if (m_world.wait() == Wait::QUESTION){
                m_world.answer(false);
            }else if (m_world.wait() == Wait::SCREEN){
                m_world.close_screen(-1);
            }else if (!m_world.choose(-1)){
                m_world.choose(0);
            }
        }
        seconds += m_world.take_frames() / 60.0;
        take_events();
    }
    //  The program stops there: "No battle started".
    const int longest = std::max(int_of(step, "p0"), 5000);
    if (seconds * 1000 > longest){
        char text[120];
        std::snprintf(text, sizeof(text), "the battle comes after about %.0f s, the program waits %d s at most", seconds, longest / 1000);
        difference(true, text, m_world.script_label());
    }
    say("battle: " + m_world.battle_name());
    fight();
    for (Event& event : take_events()){
        if (event.kind == Event::Kind::SCENE){
            m_scenes.push_back(std::move(event));
        }
    }
}


void StoryPlayer::heal(const Json& step){
    nothing_open("in front of the nurse");
    if (m_world.place().facing != EmeraldWorld::NORTH){
        m_world.face(EmeraldWorld::NORTH);      //  as ask_nurse() does
    }
    if (step.get("at") != nullptr){
        check_place(*step.get("at"));
    }
    if (!ask_nurse()){
        difference(true, "the party is not healed here");
    }
}

//  heal() of the program: she is above the player, so it looks up first.
bool StoryPlayer::ask_nurse(){
    if (m_world.place().facing != EmeraldWorld::NORTH){
        m_world.face(EmeraldWorld::NORTH);
    }
    m_facing = EmeraldWorld::NORTH;
    press_a("(the nurse)");
    return scene(4000, 30000, "YES", true, nullptr).healed;
}

void StoryPlayer::save(const Json& step){
    nothing_open("where the story saves");
    if (step.get("at") != nullptr){
        check_place(*step.get("at"));
    }
    //  src/start_menu.c BuildNormalStartMenu, and start_menu_state() of the
    //  program.
    const bool dex = int_of(step, "p0") != 0;
    const int rows = int_of(step, "p1");
    const std::pair<const char*, bool> lines[] = {
        {"FLAG_SYS_POKEDEX_GET", dex}, {"FLAG_SYS_POKEMON_GET", rows != 0}, {"FLAG_SYS_POKENAV_GET", rows == 2},
    };
    for (const auto& [flag, on] : lines){
        if (m_world.flag(std::string(flag)) != on){
            difference(true, std::string("the start menu for the save: ") + flag + " is " + (on ? "off" : "on") + ", the story says " +
                (on ? "on" : "off"));
        }
    }
}


//  grind(): to the grass, a battle on the line, to the nurse, and once more
//  with the walk back.
void StoryPlayer::grind(const Json& step){
    nothing_open("before the training");
    check_place(*step.get("at"));
    const Direction direction = EmeraldWorld::direction_from_name(upper(text_of(step, "dir")));
    const int line = std::max(2, int_of(step, "p4") & 0xff);
    auto walk = [&](const char* legs){
        for (const Json& leg : step.get(legs)->items()){
            walk_leg(m_legs->items().at(static_cast<size_t>(leg.as_int())), nullptr);
        }
        nothing_open("in the training");
    };
    for (int round = 0; round < 2; round++){
        walk(round == 0 ? "legs_to_grass" : "legs_back");
        bool grass = false;
        Json nothing;
        for (int i = 0; i < 2 * (line - 1); i++){
            m_facing = i < line - 1 ? direction : EmeraldWorld::opposite(direction);
            walk_tile(nothing, m_facing, "CHECKED", false, nullptr);
            grass = grass || m_world.wild_pokemon_at(m_world.place().x, m_world.place().y);
            nothing_open("on the line of the training");
        }
        if (!grass){
            difference(true, "no wild Pokemon on the line of the training");
        }
        //  walk_line_to() ends on the first tile, looking wherever.
        walk("legs_to_nurse");
        if (!ask_nurse()){
            difference(true, "the party is not healed after the training");
        }
    }
    if (!m_world.party().empty()){
        m_world.party()[0].level = std::max(m_world.party()[0].level, int_of(step, "p0"));
    }
}


//  teach_move(): the lead learns it from the bag.
void StoryPlayer::teach(const Json& step){
    nothing_open("before the bag");
    std::string move = text_of(step, "text");
    std::replace(move.begin(), move.end(), ' ', '_');
    bool found = false;
    for (int machine : m_world.machines(move)){
        found = found || m_world.item_count(machine) > 0;
    }
    if (!found){
        difference(true, "no TM or HM with " + move + " in the bag");
    }
    if (m_world.party().empty()){
        difference(true, "no Pokemon to teach");
        return;
    }
    if (!m_world.can_learn(m_world.party()[0].species, move)){
        difference(true, m_world.code().name_of("SPECIES_", m_world.party()[0].species) + " cannot learn " + move);
    }
    m_world.party()[0].moves.push_back(static_cast<int>(m_world.code().constant("MOVE_" + move)));
}


void StoryPlayer::press(const Json& step){
    m_scenes.clear();
    const std::string what = text_of(step, "text");
    if (what == "STARTER"){
        if (m_world.wait() != Wait::SCREEN || m_world.screen() != "STARTER"){
            difference(true, "PROF. BIRCH's bag is not open");
            return;
        }
        m_world.close_screen(starter_of_variant(m_variant));
        take_events();
        return;
    }
    //  "TRUCK": RIGHT until the player is out of the moving truck.
    const Direction direction = EmeraldWorld::direction_from_name(what == "TRUCK" ? "RIGHT" : what);
    for (int i = 0; i < std::max(1, int_of(step, "p0")); i++){
        switch (m_world.wait()){
        case Wait::NONE:
            if (direction != EmeraldWorld::NO_DIRECTION){
                m_world.face(direction);
                m_facing = direction;
            }else if (what == "A"){
                press_a("(a press of A)");
            }
            break;
        case Wait::TEXT:
            if (direction == EmeraldWorld::NO_DIRECTION){
                m_world.advance();
            }
            break;
        case Wait::QUESTION:
            if (direction == EmeraldWorld::NO_DIRECTION){
                m_world.answer(what == "A");
            }
            break;
        case Wait::CHOICE:
            if (direction != EmeraldWorld::NO_DIRECTION){
                m_world.move_cursor(direction);
            }else{
                m_world.choose(what == "A" ? m_world.choice_cursor() : -1);
            }
            break;
        case Wait::SCREEN:
            if (m_world.screen() == "OpenPokenavForTutorial"){
                if (m_pokenav == nullptr){
                    m_pokenav = std::make_unique<PokenavTutorial>();
                }
                if (m_pokenav->press(what)){
                    m_pokenav.reset();
                    m_world.close_screen(-1);
                }
            }else{
                difference(true, "the screen " + m_world.screen() + " is open, the story presses " + what);
                m_world.close_screen(-1);
            }
            break;
        case Wait::BATTLE:
            difference(true, "a battle is on, the story presses " + what);
            fight();
            break;
        }
        for (Event& event : take_events()){
            if (event.kind == Event::Kind::SCENE){
                m_scenes.push_back(std::move(event));
            }
        }
    }
    if (m_world.wait() == Wait::SCREEN && m_world.screen() == "OpenPokenavForTutorial" && what == "B"){
        difference(true, "the POKeNAV is still open: it lets go only after a call");
        m_pokenav.reset();
        m_world.close_screen(-1);
        take_events();
    }
}


//  AutoStory::program() of PokemonRSE_AutoStory.cpp.
void StoryPlayer::play_step(const Json& step, const Json* next){
    const std::string type = text_of(step, "type");
    const bool battle_next = next != nullptr && text_of(*next, "type") == "BATTLE";
    if (type == "WALK" || type == "SAVE" || type == "GRIND"){
        m_scene_before = false;
    }
    if (type == "WALK"){
        walk_leg(m_legs->items().at(static_cast<size_t>(int_of(step, "leg"))), next);
    }else if (type == "TALK" || type == "TALK_YES" || type == "TALK_NO"){
        if (battle_next && m_battled_on_approach){
            return;
        }
        nothing_open("before a talk");
        if (int_of(step, "p1") > 0){
            //  They walk around: A on whoever comes by, until a question was
            //  answered.
            for (int which = 0; m_world.wait_for_someone(which); which++){
                m_asks_later = true;
                press_a("(someone who walks by)");
                const int asked = scene(1000, 60000, "YES", battle_next, next).asked;
                m_asks_later = false;
                if (asked > 0){
                    return;
                }
            }
            difference(true, "nobody who walks by here asks a question");
            return;
        }
        press_a("(a talk)");
        Scene result = scene(1000, 60000, type == "TALK_YES" ? "YES" : "", battle_next, next);
        if (battle_next && !result.battle && !m_battled_on_way){
            difference(true, "the talk does not end in a battle");
        }
    }else if (type == "CUTSCENE"){
        place_unknown();
        if (m_world.wait() == Wait::NONE && m_scenes.empty() && m_world.stills().empty()){
            if (!m_scene_before && !m_battled_on_way){
                difference(true, "nothing happens here, the story has a scene");
            }else{
                say("nothing more: the scene was over in the step before");
            }
            return;
        }
        scene(int_of(step, "p0"), int_of(step, "p1"), text_of(step, "text"), battle_next, next);
    }else if (type == "BATTLE" || type == "SCRIPTED_BATTLE"){
        battle(step);
    }else if (type == "HEAL"){
        heal(step);
    }else if (type == "SAVE"){
        save(step);
    }else if (type == "GRIND"){
        grind(step);
    }else if (type == "TEACH_HM"){
        teach(step);
    }else if (type == "PRESS"){
        press(step);
    }else if (type != "WAIT"){
        difference(true, "the program does not play steps of the type " + type + " in this game");
    }
}

void StoryPlayer::play(const std::string& until, int until_step){
    const std::string start = from;
    m_reached_from = start.empty();
    for (const Json& segment : m_segments->items()){
        m_segment = text_of(segment, "id");
        m_reached_from = m_reached_from || m_segment.compare(0, start.size(), start) == 0;
        const std::map<std::string, int> before = m_world.snapshot();
        if (traced()){
            std::printf("\n%s %s (%s)\n", m_variant.c_str(), m_segment.c_str(), text_of(segment, "title").c_str());
        }
        const std::vector<Json>& list = segment.get("steps")->items();
        for (size_t i = 0; i < list.size(); i++){
            if (m_segment == until && static_cast<int>(i) == until_step){
                return;
            }
            m_step = static_cast<int>(i);
            m_type = text_of(list[i], "type");
            m_label = text_of(list[i], "label");
            if (i == 0 && m_world.idle() && m_scenes.empty()){
                check_place(*segment.get("start"));
            }
            if (traced()){
                std::printf("   %2d %s \"%s\"  %s\n", m_step, m_type.c_str(), m_label.c_str(), name(m_world.place()).c_str());
            }
            play_step(list[i], i + 1 < list.size() ? &list[i + 1] : nullptr);
            check_healed(list[i]);
            steps++;
        }
        if (m_segment == until){
            throw std::runtime_error("The segment " + until + " has no step " + std::to_string(until_step));
        }
        nothing_open("at the end of the segment");
        check_place(*segment.get("end"));
        if (traced()){
            std::map<std::string, int> after = m_world.snapshot();
            std::string changes;
            for (const auto& [what, value] : after){
                auto it = before.find(what);
                if (it == before.end() || it->second != value){
                    changes += " " + what + "=" + std::to_string(value);
                }
            }
            for (const auto& [what, value] : before){
                if (after.count(what) == 0){
                    changes += " " + what + "=0";
                }
            }
            std::printf("   CHANGED:%s\n", changes.c_str());
        }
    }
    if (!until.empty()){
        throw std::runtime_error("The story has no segment " + until);
    }
}


void print(const Difference& d, const char* when){
    std::printf("  %s %s %d %s \"%s\" at %s: %s%s%s%s%s\n", d.error ? "ERROR" : "note ", d.segment.c_str(), d.step, d.type.c_str(),
        d.label.c_str(), d.at.c_str(), d.text.c_str(), d.script.empty() ? "" : " [", d.script.c_str(), d.script.empty() ? "" : "]", when);
}

}


HoennGame game_of_variant(const std::string& variant){
    const std::string name = upper(variant);
    return name.compare(0, 5, "RUBY_") == 0 ? HoennGame::RUBY :
        name.compare(0, 9, "SAPPHIRE_") == 0 ? HoennGame::SAPPHIRE : HoennGame::EMERALD;
}
int starter_of_variant(const std::string& variant){
    const std::string name = upper(variant).substr(variant.rfind('_') + 1);     //  npos + 1 = 0
    static const char* const STARTERS[] = {"TREECKO", "TORCHIC", "MUDKIP"};
    for (int i = 0; i < 3; i++){
        if (name == STARTERS[i]){
            return i;
        }
    }
    throw std::runtime_error("No starter in the variant " + variant);
}


int replay_hoenn(const ReplayOptions& options){
    const auto begin = std::chrono::steady_clock::now();
    std::map<HoennGame, std::unique_ptr<EmeraldWorld>> worlds;
    const Json story = Json::parse(read_file(options.story));
    int errors_of_all = 0;
    //  Once with the trainers who turn around looking away, and once with them
    //  seeing the player wherever they can. In Ruby and Sapphire both once more
    //  with trainers who see as in the European editions.
    struct Round{
        bool see;
        bool european;
        const char* text;
    };
    static const Round ROUNDS[] = {
        {false, false, ""}, {true, false, " (when the trainers who turn around look here)"},
        {true, true, " (when the trainers see as in a European edition)"},
        {false, true, " (when the trainers see as in a European edition, and those who turn around look away)"},
    };
    for (const std::string& variant : split(options.variants)){
        if ((game_of_variant(variant) != HoennGame::EMERALD) != options.ruby){
            throw std::runtime_error(options.ruby ? variant + ": the variants of Ruby and Sapphire are RUBY_TREECKO, SAPPHIRE_MUDKIP, ..." :
                variant + ": the variants of Emerald are TREECKO, TORCHIC and MUDKIP");
        }
        std::unique_ptr<EmeraldWorld>& mine = worlds[game_of_variant(variant)];
        if (mine == nullptr){
            mine = std::make_unique<EmeraldWorld>(options.decomp, game_of_variant(variant));
        }
        EmeraldWorld& world = *mine;
        std::vector<Difference> found;
        std::vector<const Round*> when;         //  found in which round
        std::set<std::string> known;
        std::string summary;
        std::map<std::string, int> notes;
        for (const Round& round : ROUNDS){
            if (round.european && !world.ruby()){
                continue;
            }
            world.turning_trainers_see = round.see;
            world.european_trainers = round.european;
            StoryPlayer player(world, story, variant);
            player.trace = options.trace && !round.see && !round.european;
            player.from = options.from;
            player.play();
            for (Difference& d : player.differences){
                if (known.insert(d.key()).second){
                    found.push_back(std::move(d));
                    when.push_back(&round);
                }
            }
            if (!round.see && !round.european){
                notes = player.notes;
                summary = std::to_string(player.steps) + " steps, " + std::to_string(player.tiles) + " tiles, " +
                    std::to_string(player.battles) + " battles";
            }
        }
        int errors = 0;
        int lesser = 0;
        std::printf("%s\n", variant.c_str());
        bool on = options.from.empty();
        for (size_t i = 0; i < found.size(); i++){
            if (i != 0 && when[i] != when[i - 1]){
                on = options.from.empty();
            }
            on = on || found[i].segment >= options.from;
            if (!on){
                continue;
            }
            print(found[i], when[i]->text);
            (found[i].error ? errors : lesser)++;
        }
        for (const auto& [text, count] : notes){
            if (options.trace){
                std::printf("  not played: %s (%d times)\n", text.c_str(), count);
            }
        }
        std::printf("%-8s %s: %d errors, %d notes\n", variant.c_str(), summary.c_str(), errors, lesser);
        errors_of_all += errors;
    }
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
    std::printf("%s (%.1f s)\n", errors_of_all == 0 ? "The game does what the story says." : "The game does something else than the story.",
        seconds);
    return errors_of_all == 0 ? 0 : 1;
}


void play_until(
    EmeraldWorld& world, const Json& story, const std::string& variant, const std::string& segment_id, int step_index
){
    StoryPlayer player(world, story, variant);
    player.strict = true;
    player.play(segment_id, step_index);
}



}
}
