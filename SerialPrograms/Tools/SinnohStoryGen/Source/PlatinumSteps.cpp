/*  Sinnoh Story Generator: the steps that only the game on the DS has
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Catching, teaching, shopping and training: the program does them itself, in
 *  the menus and in battles. Here is only where, what for and with which money,
 *  and all of it has to be possible at that moment.
 *
 */

#include "Story.h"
#include "GameFacts.h"

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{


//  How long a row of grass has to be to walk up and down.
static const int ROW_TILES = 3;



void Story::start_game(){
    done(begin("new_game"), "start a new game");
    done(begin("options"), "fast text, no battle animations, no question to change Pokemon");
}


//  The nearest place in the grass where nobody comes along.
void Story::to_grass(StoryStep& step, const std::string& for_what){
    const auto rows = m_world.wild_rows(ROW_TILES);
    World::Goal goal;
    goal.text = "grass to " + for_what;
    goal.here = [&](const Place& place){ return !place.surf && rows.count({place.x, place.z}) != 0; };
    if (!m_world.walk(goal)){
        fail("led away from " + goal.text);
    }
    const auto row = rows.find({m_world.x(), m_world.z()});
    if (row == rows.end()){
        fail("no " + goal.text);
    }
    step.grass = {row->second.first, row->second.second};
}


void Story::catch_wild(const std::string& species){
    const GameFacts::Wild wild = m_world.decomp().facts()->wild(m_world.map().id, species);
    if (wild.chance == 0){
        fail("no wild " + species + " here");
    }
    const std::vector<std::string>& all = m_world.decomp().names().species;
    const auto found = std::find(all.begin(), all.end(), species);
    if (found == all.end()){
        fail("there is no " + species);
    }
    StoryStep step = begin("catch");
    to_grass(step, "catch " + species);
    //  Which ball does not matter much: the program throws what it has.
    step.item = item_number("POKE_BALL");
    int balls = 0;
    for (const char* ball : {"POKE_BALL", "GREAT_BALL", "ULTRA_BALL"}){
        balls += m_world.item_count(item_number(ball));
    }
    if (balls == 0){
        fail("no ball to catch " + species);
    }
    step.what = species;
    step.count = balls;
    step.chance = wild.chance;
    step.low = wild.low;
    step.high = wild.high;
    step.slot = static_cast<int>(m_world.party().size());
    m_world.join_party(static_cast<int>(found - all.begin()));
    m_world.journal().notes.emplace_back("catch " + species);
    done(std::move(step), "catch " + species);
}

void Story::teach(const std::string& item, const std::string& species){
    const Names& names = m_world.decomp().names();
    if (m_world.item_count(item_number(item)) == 0){
        fail("no " + item + " to teach");
    }
    if (!m_world.decomp().facts()->can_learn(species, item)){
        fail(species + " cannot learn " + item);
    }
    StoryStep step = begin("teach");
    step.item = item_number(item);
    step.move = m_world.decomp().facts()->move_of(step.item);
    step.what = species;
    for (size_t i = 0; i < m_world.party().size() && step.slot < 0; i++){
        if (names.species_name(m_world.party()[i].species) == species){
            step.slot = static_cast<int>(i);
            m_world.learn_move(i, step.move);
        }
    }
    if (step.slot < 0){
        fail("no " + species + " to teach " + item);
    }
    const std::string text = "teach " + species + " " + names.moves.at(static_cast<size_t>(step.move));
    m_world.journal().notes.emplace_back(text);
    done(std::move(step), text);
}

void Story::teach_fighter(const std::string& item, const std::vector<std::string>& only){
    const Names& names = m_world.decomp().names();
    StoryStep step = begin("teach");
    step.item = item_number(item);
    step.move = m_world.decomp().facts()->move_of(step.item);
    step.fighter = true;
    for (const std::string& species : only){
        const auto found = std::find(names.species.begin(), names.species.end(), species);
        if (found == names.species.end()){
            fail("there is no " + species);
        }
        step.only.emplace_back(static_cast<int>(found - names.species.begin()));
    }
    const std::string text = "teach the starter " + names.moves.at(static_cast<size_t>(step.move));
    if (only.empty() || std::find(step.only.begin(), step.only.end(), m_world.starter()) != step.only.end()){
        //  As it is by now: it has at least the level of the last training.
        const std::string fighter = m_world.decomp().facts()->grown(names.species_name(m_world.starter()), m_level);
        if (!m_world.decomp().facts()->can_learn(fighter, item)){
            fail(fighter + " cannot learn " + item);
        }
        //  It is used up, but an HM is not.
        if (item.rfind("HM", 0) != 0){
            m_world.take_item(step.item, 1);
        }else if (m_world.item_count(step.item) == 0){
            fail("no " + item + " to teach");
        }
        m_world.journal().notes.emplace_back(text);
    }
    done(std::move(step), text);
}


void Story::shop(int clerk, const Shopping& list){
    StoryStep step = begin("buy");
    about(step, clerk);
    std::string text;
    for (const std::pair<std::string, int>& item : list){
        step.list.emplace_back(item_number(item.first), item.second);
        text += (text.empty() ? "buy " : ", ") + std::to_string(item.second) + " " + item.first;
    }
    step.money = m_world.money();
    m_world.want(step.list);
    m_world.talk_to(clerk);
    if (m_world.still_wanted() != 0){
        fail("object " + std::to_string(clerk) + " did not open a shop");
    }
    m_world.journal().notes.emplace_back(text + " (of " + std::to_string(step.money) + ")");
    done(std::move(step), text);
}
void Story::visit_mart(const std::string& mart, const Shopping& list){
    const std::string from = m_world.map().name;
    go(mart);
    int clerk = -1;
    for (const Object& object : m_world.objects()){
        //  Where there are two, the second one sells other things.
        if (clerk < 0 && m_world.decomp().names().gfx_name(object.event.gfx) == "CASHIER_F"){
            clerk = object.event.id;
        }
    }
    if (clerk < 0){
        fail("no clerk here");
    }
    shop(clerk, list);
    go(from);
}

void Story::use_item(const std::string& item, int count){
    StoryStep step = begin("use_item");
    step.item = item_number(item);
    step.count = count;
    step.what = item;
    m_world.take_item(step.item, count);
    const std::string text = "use " + std::to_string(count) + " " + item;
    m_world.journal().notes.emplace_back(text);
    done(std::move(step), text);
}
void Story::use_on_fighter(const std::string& item, int count){
    use_item(item, count);
    m_checkpoints.back().steps.back().fighter = true;
}


void Story::beat(int object){
    StoryStep step = begin("talk");
    about(step, object);
    step.beat = m_world.beat(object);
    std::string text;
    for (const std::pair<int, int>& trainer : step.beat){
        text += (text.empty() ? "beat trainer " : " and ") + std::to_string(trainer.second);
    }
    done(std::move(step), text);
}
void Story::beat(std::initializer_list<int> objects){
    for (int object : objects){
        beat(object);
    }
}


void Story::stand_by(int object){
    StoryStep step = begin("walk");
    about(step, object);
    m_world.talk_to(object, false);
    done(std::move(step), "walk up to object " + std::to_string(object));
}

//  No nurse is near: the program uses what it has bought. What that is depends on
//  the battles before, so the model only says when.
void Story::mend(){
    StoryStep step = begin("mend");
    const std::string text = "heal the party from the bag";
    m_world.journal().notes.emplace_back(text);
    done(std::move(step), text);
}


void Story::bicycle(bool on){
    StoryStep step = begin("bicycle");
    m_world.bicycle(on);
    done(std::move(step), on ? "get on the Bicycle" : "get off the Bicycle");
}


void Story::right_door(const std::vector<std::pair<int, size_t>>& doors){
    StoryStep step = begin("doors");
    for (const std::pair<int, size_t>& door : doors){
        std::shared_ptr<World> after = std::make_shared<World>(m_world);
        after->right_door(static_cast<int>(door.second));
        after->enter_warp(door.second);
        step.doors.emplace_back(door.first, after);
    }
    m_world.right_door(static_cast<int>(doors.at(0).second));
    m_world.enter_warp(doors.at(0).second);
    for (const std::pair<int, std::shared_ptr<const World>>& door : step.doors){
        if (door.second->map().id != m_world.map().id || door.second->x() != m_world.x() || door.second->z() != m_world.z()){
            fail("the doors do not lead to the same place");
        }
    }
    done(std::move(step), "through the right one of " + std::to_string(doors.size()) + " doors");
}


void Story::train(const std::string& fight, std::initializer_list<const char*> way){
    const std::vector<const char*> maps(way);
    const std::string grass = m_world.map().name;
    StoryStep step = begin("train");
    step.level = m_world.is_platinum() ? platinum_level(fight, m_world.starter()) : diamond_level(fight, m_world.starter());
    step.what = fight;
    to_grass(step, "train");
    const Stand field = stand();

    auto to_map = [&](const std::string& name){
        const MapHeader& map = m_world.decomp().map(name);
        if (m_world.map().matrix == map.matrix && m_world.decomp().matrix(map.matrix).has_headers){
            m_world.walk_to_map(map.id);
        }else{
            m_world.enter(map.id);
        }
    };
    step.heal = m_world.happenings().size();
    for (const char* map : maps){
        to_map(map);
    }
    const int heals = m_world.journal().heals;
    for (const Object& object : m_world.objects()){
        if (m_world.decomp().names().gfx_name(object.event.gfx) == "POKECENTER_NURSE"){
            m_world.talk_to(object.event.id);
            break;
        }
    }
    if (m_world.journal().heals == heals){
        fail("no nurse at the end of the way from the training");
    }
    step.back = m_world.happenings().size();
    for (size_t i = maps.size(); i-- > 1;){
        to_map(maps[i - 1]);
    }
    to_map(grass);
    m_world.walk_to(field.x, field.z);

    //  The program walks this as often as it likes.
    for (size_t i = step.heal; i < m_world.happenings().size(); i++){
        const Happening::Kind kind = m_world.happenings()[i].kind;
        if (kind == Happening::Trigger || kind == Happening::Scene || kind == Happening::Fight || kind == Happening::Item || kind == Happening::Push){
            fail("the way from the training to the nurse is not the same every time");
        }
    }
    m_level = std::max(m_level, step.level);
    m_world.journal().notes.emplace_back("train to level " + std::to_string(step.level) + " in " + grass);
    done(std::move(step), "train for " + fight);
}


}
}
