/*  Sinnoh Story Generator: the story, as steps
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"
#include "Maps.h"

#include <algorithm>
#include <cstdlib>
#include <exception>
#include <set>
#include <utility>

namespace PokemonAutomation{
namespace SinnohStoryGen{


//  Thrown to stop after a checkpoint.
struct StoryStop{};

Story::Story(World& world, std::ostream& out)
    : m_world(world)
    , m_out(out)
{}

void Story::fail(const std::string& text){
    throw WorldError(m_world.where() + ": " + text);
}

Stand Story::stand() const{
    Stand ret;
    ret.map = m_world.map().id;
    ret.x = m_world.x();
    ret.z = m_world.z();
    ret.facing = m_world.facing();
    ret.y = m_world.y();
    return ret;
}

StoryStep Story::begin(const std::string& kind) const{
    if (!m_open){
        throw WorldError("a step before the first checkpoint");
    }
    StoryStep step;
    step.kind = kind;
    step.from = stand();
    step.first = m_world.happenings().size();
    step.bicycle = m_world.on_bicycle();
    return step;
}

void Story::done(StoryStep step, const std::string& text){
    if (m_world.answers_left() != 0){
        fail("after \"" + text + "\" an answer was not asked for");
    }
    //  A scene whose steps were read wrong ends in a wall. (In the gym of
    //  Canalave the lifts are the floor.)
    if (
        m_world.map().name != "CANALAVE_CITY_GYM" && m_world.side() == DistortionWorld::Ground &&
        m_world.blocked_tile(m_world.x(), m_world.z())
    ){
        fail("after \"" + text + "\" the player stands in a wall");
    }
    step.text = text;
    step.to = stand();
    step.answers = m_given;
    step.last = m_world.happenings().size();
    m_given.clear();
    m_checkpoints.back().steps.emplace_back(std::move(step));
}


void Story::checkpoint(const std::string& id, const std::string& title){
    const bool stop = m_open && m_checkpoints.back().id == m_until;
    finish();
    if (stop){
        throw StoryStop();
    }
    Checkpoint add;
    add.id = id;
    add.title = title;
    add.start = stand();
    m_checkpoints.emplace_back(std::move(add));
    m_open = true;
    if (m_started){
        m_started(id);
    }
}

void Story::finish(){
    if (m_open){
        Checkpoint& last = m_checkpoints.back();
        last.end = stand();
        last.journal = m_world.journal();
        last.badges = m_world.badges();
        if (m_world.on_ds()){
            last.flags = m_world.flags();
            last.vars = m_world.vars();
            last.items = m_world.items();
            last.party = m_world.party();
            last.money = m_world.money();
        }
        report();
    }
    m_open = false;
    m_world.journal() = Journal();
}

void Story::report(){
    const Decomp& decomp = m_world.decomp();
    const Journal& journal = m_world.journal();
    const Checkpoint& last = m_checkpoints.back();
    m_out << last.id << " " << last.title << " -> " << m_world.where() << ", " << journal.tiles << " tiles";
    if (journal.heals != 0){
        m_out << ", healed " << journal.heals << "x";
    }
    m_out << "\n";
    for (const Battle& battle : journal.battles){
        m_out << "    " << (battle.asked ? "" : "seen by: ") << battle.kind << " #" << battle.trainer;
        if (battle.second != 0 && battle.second != battle.trainer){
            m_out << "+" << battle.second;
        }
        m_out << " " << battle.who << (battle.team.empty() ? "" : ": ") << battle.team << " (" << decomp.map(battle.map).name << ")\n";
    }
    for (const auto& wild : journal.wild_tiles){
        const MapHeader& map = decomp.map(wild.first);
        const WildEncounters& wilds = decomp.encounters(map.encounters);
        int low = 100;
        int high = 0;
        std::set<std::string> species;
        for (const WildSlot& slot : wilds.land){
            if (wilds.land_rate == 0){
                break;
            }
            low = std::min(low, slot.min_level);
            high = std::max(high, slot.max_level);
            species.insert(slot.species);
        }
        m_out << "    wild " << map.name << ": " << wild.second << " tiles";
        if (!species.empty()){
            m_out << ", level " << low << "-" << high << ":";
            for (const std::string& name : species){
                m_out << " " << name;
            }
        }
        m_out << "\n";
    }
    if (!journal.items.empty()){
        m_out << "    items:";
        for (const ItemGot& got : journal.items){
            m_out << " " << decomp.names().item(got.item) << (got.count == 1 ? "" : " x" + std::to_string(got.count)) << ",";
        }
        m_out << "\n";
    }
    for (const std::string& text : journal.notes){
        m_out << "    note: " << text << "\n";
    }
    m_out.flush();
}


void Story::go(const std::string& name){
    const MapHeader& map = m_world.decomp().map(name);
    if (m_world.map().id == map.id){
        fail("already in " + name);
    }
    StoryStep step = begin("go");
    step.target_map = map.id;
    if (m_world.map().matrix == map.matrix && m_world.decomp().matrix(map.matrix).has_headers){
        m_world.walk_to_map(map.id);
    }else{
        m_world.enter(map.id);
    }
    done(std::move(step), "go to " + name);
}
void Story::go(std::initializer_list<const char*> maps){
    for (const char* map : maps){
        go(map);
    }
}
void Story::warp(size_t index){
    StoryStep step = begin("warp");
    step.warp = static_cast<int>(index);
    m_world.enter_warp(index);
    done(std::move(step), "warp " + std::to_string(index));
}
void Story::walk(int x, int z){
    StoryStep step = begin("walk");
    step.x = x;
    step.z = z;
    m_world.walk_to(x, z);
    done(std::move(step), "walk to (" + std::to_string(x) + ", " + std::to_string(z) + ")");
}
void Story::walk_local(int x, int z){
    const MapBox box = map_box(m_world.decomp(), m_world.map().id);
    walk(box.x + x, box.z + z);
}
void Story::walk_near(int x, int z){
    StoryStep step = begin("walk");
    step.x = x;
    step.z = z;
    World::Goal goal;
    goal.text = "next to (" + std::to_string(x) + ", " + std::to_string(z) + ")";
    goal.here = [=](const Place& place){ return std::abs(place.x - x) + std::abs(place.z - z) == 1; };
    if (!m_world.walk(goal)){
        fail("led away from " + goal.text);
    }
    done(std::move(step), "walk " + goal.text);
}
//  Who or what stands there now, before it walks off.
void Story::about(StoryStep& step, int object) const{
    const Object* target = m_world.find_object(object);
    if (target == nullptr){
        return;     //  The step says so itself.
    }
    step.object = object;
    step.gfx = m_world.decomp().names().gfx_name(target->event.gfx);
    step.x = target->x;
    step.z = target->z;
    step.script = target->event.script;
}
void Story::talk(int object){
    StoryStep step = begin("talk");
    about(step, object);
    m_world.talk_to(object);
    done(std::move(step), "talk to object " + std::to_string(object));
}
void Story::talk(int object, const std::vector<int>& answers){
    for (int value : answers){
        answer(value);
    }
    talk(object);
}
void Story::check(int x, int z){
    StoryStep step = begin("check");
    step.x = x;
    step.z = z;
    m_world.talk_to_tile(x, z);
    done(std::move(step), "check (" + std::to_string(x) + ", " + std::to_string(z) + ")");
}
void Story::check(int x, int z, const std::vector<int>& answers){
    for (int value : answers){
        answer(value);
    }
    check(x, z);
}
void Story::trigger(int script){
    StoryStep step = begin("trigger");
    step.script = script;
    m_world.step_on_trigger(script);
    done(std::move(step), "start scene " + std::to_string(script));
}
void Story::answer(int value){
    m_given.emplace_back(value);
    m_world.answer(value);
}
void Story::press(Dir dir, int times){
    StoryStep step = begin("press");
    step.count = times;
    for (int i = 0; i < times; i++){
        if (m_world.press(dir) == World::Moved::Blocked){
            fail(std::string("blocked to the ") + dir_name(dir));
        }
    }
    done(std::move(step), std::string("press ") + dir_name(dir) + " " + std::to_string(times) + "x");
}
void Story::push(Dir dir, int times){
    StoryStep step = begin("push");
    step.count = times;
    for (int i = 0; i < times; i++){
        if (m_world.press(dir) == World::Moved::Blocked){
            fail(std::string("the boulder does not go ") + dir_name(dir));
        }
        //  The boulder went; now the player follows.
        if (i + 1 < times && m_world.press(dir) == World::Moved::Blocked){
            fail(std::string("cannot follow the boulder ") + dir_name(dir));
        }
    }
    done(std::move(step), std::string("push ") + dir_name(dir) + " " + std::to_string(times) + "x");
}

void Story::lift(int x, int z){
    StoryStep step = begin("go");
    step.x = x;
    step.z = z;
    m_world.take_lift(x, z);
    step.target_map = m_world.map().id;
    done(std::move(step), "the lift at (" + std::to_string(x) + ", " + std::to_string(z) + ")");
}
void Story::down_the_water(){
    StoryStep step = begin("go");
    m_world.down_the_water();
    step.target_map = m_world.map().id;
    done(std::move(step), "down the falling water");
}
void Story::boulder(int object, int x, int z){
    StoryStep step = begin("push");
    about(step, object);
    const std::string where = "(" + std::to_string(x) + ", " + std::to_string(z) + ")";
    m_world.push_boulder(object, x, z);
    done(std::move(step), "push boulder " + std::to_string(object) + " to " + where);
}

void Story::heal(){
    const int heals = m_world.journal().heals;
    StoryStep step = begin("heal");
    for (const Object& object : m_world.objects()){
        if (m_world.decomp().names().gfx_name(object.event.gfx) == "POKECENTER_NURSE"){
            about(step, object.event.id);
            m_world.talk_to(object.event.id);
            if (m_world.journal().heals == heals){
                fail("the nurse did not heal");
            }
            done(std::move(step), "heal");
            return;
        }
    }
    fail("there is no nurse here");
}
void Story::visit_center(const std::string& center){
    const std::string from = m_world.map().name;
    go(center);
    heal();
    go(from);
}
void Story::item(int object){
    const size_t before = m_world.journal().items.size();
    StoryStep step = begin("item");
    about(step, object);
    m_world.talk_to(object);
    if (m_world.journal().items.size() == before){
        fail("object " + std::to_string(object) + " gave no item");
    }
    step.what = m_world.decomp().names().item(m_world.journal().items.back().item);
    step.count = m_world.journal().items.back().count;
    done(std::move(step), "item " + std::to_string(object));
}
void Story::buy(const std::string& item, int count){
    item_number(item);
    StoryStep step = begin("buy");
    step.what = item;
    step.count = count;
    const std::string text = "buy " + std::to_string(count) + " " + item;
    m_world.journal().notes.emplace_back(text);
    done(std::move(step), text);
}
void Story::catch_one(const std::string& species){
    StoryStep step = begin("catch");
    step.what = species;
    step.count = 1;
    m_world.set_party_size(m_world.party_size() + 1);
    m_world.journal().notes.emplace_back("catch " + species);
    done(std::move(step), "catch " + species);
}
void Story::fly(const std::string& map){
    StoryStep step = begin("fly");
    step.target_map = m_world.decomp().map(map).id;
    m_world.fly(step.target_map);
    done(std::move(step), "fly to " + map);
}
void Story::note(const std::string& text){
    StoryStep step = begin("note");
    m_world.journal().notes.emplace_back(text);
    done(std::move(step), text);
}


void Story::checked(const std::string& text){
    m_checkpoints.back().checks.emplace_back(text);
}
void Story::expect_map(const std::string& map){
    if (m_world.map().name != map){
        fail("expected to be in " + map);
    }
    checked("map " + map);
}
void Story::expect_badge(int badge){
    if (!m_world.badge(badge)){
        fail("expected badge " + std::to_string(badge + 1));
    }
    checked("badge " + std::to_string(badge + 1));
}
int Story::item_number(const std::string& name) const{
    const std::vector<std::string>& items = m_world.decomp().names().items;
    auto iter = std::find(items.begin(), items.end(), name);
    if (iter == items.end()){
        throw WorldError("there is no item " + name);
    }
    return static_cast<int>(iter - items.begin());
}
bool Story::has_item(const std::string& item) const{
    return m_world.item_count(item_number(item)) > 0;
}
void Story::expect_item(const std::string& item){
    if (!has_item(item)){
        fail("expected to have " + item);
    }
    checked("item " + item);
}
void Story::expect_flag(int flag, bool on){
    if (m_world.flag(flag) != on){
        fail("expected flag " + std::to_string(flag) + (on ? " on" : " off"));
    }
    checked("flag " + std::to_string(flag) + (on ? " on" : " off"));
}
void Story::expect_var(int var, int value){
    if (m_world.var(var) != value){
        fail("expected variable " + std::to_string(var) + " to be " + std::to_string(value) + ", it is " + std::to_string(m_world.var(var)));
    }
    checked("variable " + std::to_string(var) + " is " + std::to_string(value));
}
void Story::expect_rival_beaten(int first){
    expect_beaten(first + ((m_world.starter() - 387) / 3 + 1) % 3);
}
void Story::expect_beaten(int trainer){
    //  By the battles, not by the trainer's flag: Diamond's scripts do not set
    //  one for a rival or a Grunt in a scene.
    const std::vector<Battle>& battles = m_world.battles();
    if (std::none_of(battles.begin(), battles.end(), [=](const Battle& battle){ return battle.trainer == trainer || battle.second == trainer; })){
        fail("expected trainer " + std::to_string(trainer) + " to be beaten");
    }
    checked("trainer " + std::to_string(trainer) + " beaten");
}


void play_chapter_00(Story& story);
void play_chapter_01(Story& story);
void play_chapter_02(Story& story);
void play_chapter_03(Story& story);
void play_chapter_04(Story& story);
void play_chapter_05(Story& story);
void play_chapter_06(Story& story);
void play_chapter_07(Story& story);
void play_chapter_08(Story& story);
void play_chapter_09(Story& story);

const std::vector<Chapter>& chapters(){
    static const std::vector<Chapter> LIST = {
        {"00", "Twinleaf Town to Jubilife City", play_chapter_00},
        {"01", "Roark, to Floaroma Town", play_chapter_01},
        {"02", "Mars and Gardenia", play_chapter_02},
        {"03", "Jupiter, Hearthome City and Maylene", play_chapter_03},
        {"04", "Wake, to Celestic Town", play_chapter_04},
        {"05", "Fantina", play_chapter_05},
        {"06", "Byron and the library", play_chapter_06},
        {"07", "The three lakes and Candice", play_chapter_07},
        {"08", "Galactic HQ, Spear Pillar and Volkner", play_chapter_08},
        {"09", "The Pokemon League", play_chapter_09},
    };
    return LIST;
}

bool play_story(Story& story, const std::string& until, std::ostream& out){
    story.stop_after(until);
    story.world().new_game();
    try{
        const World& world = story.world();
        for (const Chapter& chapter : world.is_platinum() ? platinum_chapters() : world.on_ds() ? diamond_chapters() : chapters()){
            chapter.play(story);
            story.finish();
            if (!until.empty() && (until == chapter.id || until == story.checkpoints().back().id)){
                break;
            }
        }
        return true;
    }catch (const StoryStop&){
        return true;
    }catch (const std::exception& e){
        story.finish();
        out << "STOPPED: " << e.what() << "\n";
        return false;
    }
}


}
}
