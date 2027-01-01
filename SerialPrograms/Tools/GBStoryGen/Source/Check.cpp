/*  Game Boy Story Generator: whether a story can be played as it is written
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <map>
#include <set>
#include <stdexcept>
#include "Check.h"

namespace GBStoryGen{

namespace Story_ = PokemonAutomation::AIPlaysAll::GameBoyStory;


int chapter_of(const std::string& id){
    if (id.size() < 5 || id[0] != 'C'){
        return -1;
    }
    size_t at = 1;
    int ret = 0;
    while (at < id.size() && id[at] >= '0' && id[at] <= '9'){
        ret = ret * 10 + (id[at++] - '0');
    }
    if (at == 1 || at + 4 > id.size() || id[at] != '_' || id[at + 3] != '_'){
        return -1;
    }
    for (size_t c = at + 1; c < id.size(); c++){
        const char letter = id[c];
        const bool digit = letter >= '0' && letter <= '9';
        if (c < at + 3 ? !digit : !digit && letter != '_' && !(letter >= 'A' && letter <= 'Z')){
            return -1;
        }
    }
    return ret;
}
std::vector<std::string> words_of(const std::string& list){
    std::vector<std::string> ret;
    std::string now;
    for (const char c : list + "|"){
        if (c != '|'){
            now += c;
            continue;
        }
        if (!now.empty()){
            ret.push_back(now);
        }
        now.clear();
    }
    return ret;
}

Numbers condition_numbers(const Game& game, const Cond& condition){
    switch (condition.what){
    case What::EVENT:   return {game.event(condition.name), 0};
    case What::GONE:    return {game.toggle(condition.name), 0};
    case What::ITEM:    return {game.item(condition.name), std::max(1, condition.number)};
    case What::BADGE:   return {game.badge(condition.name), 0};
    case What::MAP:     return {game.map(condition.name).number, 0};
    case What::SPECIES: return {game.species(condition.name), 0};
    case What::MOVE:    return {game.move(condition.name), 0};
    case What::TOWN:    return {game.town(condition.name), 0};
    case What::LEVEL:
    case What::MONEY:
    case What::TEAM:    return {condition.number, 0};
    case What::HALL:    return {0, 0};
    }
    throw std::runtime_error("an unknown kind of condition");
}


namespace{

std::string place_words(const Step& step){
    std::string ret = step.map;
    if (step.x >= 0){
        ret += " (" + std::to_string(step.x) + ", " + std::to_string(step.y) + ")";
    }
    return ret;
}
std::string person_words(const Step& step){
    return
        !step.person.empty() ? step.person + " of " + step.map :
        step.person_number > 0 ? "person " + std::to_string(step.person_number) + " of " + step.map : place_words(step);
}
std::string condition_words(const Cond& condition){
    const std::string name = condition.name;
    const std::string number = std::to_string(condition.number);
    std::string ret;
    switch (condition.what){
    case What::EVENT:   ret = name; break;
    case What::GONE:    ret = "gone: " + name; break;
    case What::ITEM:    ret = (condition.number > 1 ? number + " " : "") + name; break;
    case What::BADGE:   ret = name + " badge"; break;
    case What::MAP:     ret = "on " + name; break;
    case What::SPECIES: ret = "a " + name + " in the team"; break;
    case What::MOVE:    ret = "knows " + name; break;
    case What::LEVEL:   ret = "level " + number; break;
    case What::TOWN:    ret = "was in " + name; break;
    case What::MONEY:   ret = "money " + number + "00"; break;
    case What::HALL:    ret = "Hall of Fame"; break;
    case What::TEAM:    ret = "a team of " + number; break;
    }
    return (condition.is_not ? "not " : "") + ret;
}

}

std::string condition_words(const Done& done){
    std::string ret;
    for (const std::vector<Cond>& group : done.groups){
        ret += ret.empty() ? "" : ", or ";
        for (size_t c = 0; c < group.size(); c++){
            ret += (c == 0 ? "" : " and ") + condition_words(group[c]);
        }
    }
    return ret;
}
std::string step_words(const Step& step){
    switch (step.type){
    case StepType::WALK:        return "Walk to " + place_words(step);
    case StepType::TALK:        return "Talk to " + person_words(step);
    case StepType::HEAL:        return "Heal";
    case StepType::BUY:         return "Buy " + step.item + " at " + person_words(step) + " until there are " + std::to_string(step.b);
    case StepType::SELL:        return "Sell " + step.item + " at " + person_words(step);
    case StepType::TEACH:       return "Teach " + step.item + " to " + step.text;
    case StepType::USE:         return "Use " + step.item + (step.map.empty() ? " on " + step.text : " at " + person_words(step));
    case StepType::CATCH:       return "Catch " + step.text + " at " + place_words(step);
    case StepType::TRAIN:       return "Train to level " + std::to_string(step.a) + " at " + place_words(step);
    case StepType::FIELD:
        return step.text + (step.map.empty() ? "" : step.text == "FLY" ? " to " + step.map : " at " + person_words(step)) +
            (step.text == "STRENGTH" ? " to (" + std::to_string(step.a) + ", " + std::to_string(step.b) + ")" : "");
    case StepType::ELEVATOR:    return "Take " + step.map + " to " + step.text;
    case StepType::LEAD:        return "To the front: " + step.text;
    case StepType::CHOOSE:      return "Choose " + step.text;
    case StepType::SAVE:        return "Save";
    case StepType::PUZZLE:      return "Solve puzzle " + std::to_string(step.a) + " in " + place_words(step);
    }
    return "?";
}


namespace{

class Checker{
public:
    Checker(const Game& game, const Story& story) : m_game(game), m_story(story){}
    std::vector<std::string> run();

private:
    const Game& m_game;
    const Story& m_story;
    std::vector<std::string> m_complaints;
    std::string m_where;
    //  Starter -> who was put in front of the team by the last LEAD step.
    std::map<std::string, std::string> m_first;
    std::set<std::string> m_reached;

    void complain(const std::string& text){
        m_complaints.push_back(m_where + ": " + text);
    }
    //  Looks something up; a name that is not there is a complaint.
    template <typename Function>
    bool look_up(const Function& function){
        try{
            function();
            return true;
        }catch (const std::runtime_error& error){
            complain(error.what());
            return false;
        }
    }

    void reach();
    std::vector<std::string> starters_of(const Step& step) const{
        return step.starters.empty() ? m_story.starters : step.starters;
    }
    std::vector<std::string> editions_of(const Step& step) const{
        return step.editions.empty() ? m_game.editions() : step.editions;
    }

    bool stands(const std::string& map, int x, int y) const{
        return m_game.floor(map, x, y) != Game::Floor::WALL;
    }
    //  Whether one can stand beside it, or talk to it over a counter.
    bool beside(const std::string& map, int x, int y) const;
    bool can_be(const std::string& map, const std::vector<Cond>& group, std::string& problem) const;
    void check_done(const Done& done, const std::string& map, const std::string& what);
    void check_step(const Step& step, const std::string& map);
    void check_segment(const Segment& segment);
};

void Checker::reach(){
    std::vector<std::string> open = {m_game.generation() == 1 ? "REDS_HOUSE_2F" : "PLAYERS_HOUSE_2F"};
    m_reached.insert(open[0]);
    while (!open.empty()){
        const std::string map = open.back();
        open.pop_back();
        for (const std::string& next : m_game.ways_out(map)){
            if (m_reached.insert(next).second){
                open.push_back(next);
            }
        }
    }
}
bool Checker::beside(const std::string& map, int x, int y) const{
    const int steps[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
    for (const auto& step : steps){
        if (stands(map, x + step[0], y + step[1])){
            return true;
        }
        if (m_game.counter(map, x + step[0], y + step[1]) && stands(map, x + 2 * step[0], y + 2 * step[1])){
            return true;
        }
    }
    return false;
}

//  Whether all of the group can come true through this map.
bool Checker::can_be(const std::string& map, const std::vector<Cond>& group, std::string& problem) const{
    for (const Cond& condition : group){
        bool can = m_game.can_set(map, condition);
        for (const std::string& next : m_game.leads_to(map)){
            can = can || m_game.can_set(next, condition);
        }
        if (can){
            continue;
        }
        std::string who;
        size_t count = 0;
        for (const std::string& other : m_game.who_sets(condition)){
            if (++count <= 6){
                who += (who.empty() ? "" : ", ") + other;
            }
        }
        problem = "nothing in " + map + " makes it true: " + condition_words(condition) + " (" + (who.empty() ? "nobody does" : "done by: " + who) + ")";
        return false;
    }
    return true;
}
void Checker::check_done(const Done& done, const std::string& map, const std::string& what){
    if (done.groups.size() > 200){
        complain(what + "too many groups of conditions");
    }
    bool names = true;
    for (const std::vector<Cond>& group : done.groups){
        if (group.empty()){
            complain(what + "an empty group of conditions");
        }
        for (const Cond& condition : group){
            names = look_up([&]{ condition_numbers(m_game, condition); }) && names;
        }
    }
    if (!names || map.empty() || done.groups.empty()){
        return;
    }
    for (const std::vector<Cond>& group : done.groups){
        for (const Cond& condition : group){
            if (condition.what != What::GONE || condition.is_not){
                continue;
            }
            for (const Object& object : m_game.map(map).objects){
                if (object.hidden && object.flag == condition.name){
                    complain(what + object.name + " is not there at the start of the game: it would look done before it began");
                }
            }
        }
    }
    //  One group has to be able to become true here. The others have to be able
    //  to somewhere.
    std::string first_problem;
    bool one = false;
    for (const std::vector<Cond>& group : done.groups){
        std::string problem;
        if (can_be(map, group, problem)){
            one = true;
            continue;
        }
        first_problem = first_problem.empty() ? problem : first_problem;
        for (const Cond& condition : group){
            if (m_game.who_sets(condition).empty()){
                complain(what + "no map makes it true: " + condition_words(condition));
            }
        }
    }
    if (!one){
        complain(what + first_problem);
    }
}

void Checker::check_step(const Step& step, const std::string& last_map){
    if (step.say.empty()){
        complain("no label");
    }
    if (step.condition.groups.empty() && (step.flags & Story_::STEP_ONCE) == 0 && step.type != StepType::SAVE){
        complain("neither a condition nor once()");
    }
    for (const std::string& one : step.starters){
        if (std::find(m_story.starters.begin(), m_story.starters.end(), one) == m_story.starters.end()){
            complain("no such starter: " + one);
        }
    }
    for (const std::string& one : step.editions){
        if (std::find(m_story.editions.begin(), m_story.editions.end(), one) == m_story.editions.end()){
            complain("no such edition: " + one);
            return;
        }
    }

    const bool flies = step.type == StepType::FIELD && step.text == "FLY";
    const Object* person = nullptr;
    if (!step.map.empty()){
        if (!look_up([&]{ m_game.map(step.map); })){
            return;
        }
        if (m_reached.find(step.map) == m_reached.end()){
            complain("no way leads to " + step.map);
        }
        if (!step.person.empty() && !look_up([&]{ person = &m_game.object(step.map, step.person); })){
            return;
        }
        const Map& map = m_game.map(step.map);
        if (step.person_number > 0){
            if ((size_t)step.person_number > map.objects.size()){
                complain(step.map + " has only " + std::to_string(map.objects.size()) + " persons and things");
                return;
            }
            person = &map.objects[(size_t)step.person_number - 1];
        }
        if (step.x >= 0 && (step.y < 0 || step.x >= map.width || step.y >= map.height)){
            complain("not inside of " + place_words(step) + ": it is " + std::to_string(map.width) + " x " + std::to_string(map.height));
            return;
        }
    }else if (
        step.type == StepType::WALK || step.type == StepType::TALK || step.type == StepType::BUY || step.type == StepType::SELL ||
        step.type == StepType::CATCH || step.type == StepType::TRAIN || step.type == StepType::FIELD || step.type == StepType::ELEVATOR
    ){
        if (step.text != "FLASH"){
            complain("no map");
            return;
        }
    }

    const auto at_wall = [&](int x, int y){
        return !stands(step.map, x, y);
    };
    if (person != nullptr && !beside(step.map, person->x, person->y)){
        complain("nobody can stand beside " + person_words(step));
    }

    switch (step.type){
    case StepType::WALK:
        if (step.x >= 0 && at_wall(step.x, step.y)){
            complain("nobody can stand on " + place_words(step));
        }
        break;
    case StepType::TALK:
        if (person == nullptr){
            if (step.x < 0){
                complain("nobody to talk to");
            }else if (!beside(step.map, step.x, step.y)){
                complain("nobody can stand beside " + place_words(step));
            }else if (!m_game.thing(step.map, step.x, step.y)){
                complain("there is no sign, machine or hidden thing on " + place_words(step));
            }
            break;
        }
        for (const std::vector<Cond>& group : step.condition.groups){
            for (const Cond& condition : group){
                if (condition.is_not || person->item.empty() || step.condition.groups.size() > 1){
                    continue;
                }
                if (condition.what == What::ITEM && condition.name != person->item){
                    complain(person_words(step) + " is " + person->item + ", not " + condition.name);
                }
                if (condition.what == What::GONE && condition.name != person->flag){
                    complain(person_words(step) + " goes with " + person->flag + ", not with " + condition.name);
                }
            }
        }
        break;
    case StepType::BUY:
        if (look_up([&]{ m_game.item(step.item); })){
            if (step.b <= 0 || step.b > 99){
                complain("buy how many? (1 to 99)");
            }
            if (person == nullptr){
                complain("which clerk?");
            }else if (!m_game.clerk_sells(step.map, *person, step.item)){
                complain(person_words(step) + " does not sell " + step.item);
            }
        }
        break;
    case StepType::SELL:
        look_up([&]{ m_game.item(step.item); });
        if (person == nullptr){
            complain("which clerk?");
        }
        break;
    case StepType::TEACH:
        if (!look_up([&]{ m_game.item(step.item); })){
            break;
        }
        for (const std::string& starter : starters_of(step)){
            bool learns = false;
            for (const std::string& word : words_of(step.text)){
                const auto first = m_first.find(starter);
                const std::string name = word != "LEAD" ? word : first == m_first.end() ? starter : first->second;
                look_up([&]{
                    m_game.species(name);
                    for (const std::string& one : m_game.family(name)){
                        learns = learns || m_game.learns(one, step.item);
                    }
                });
            }
            if (!learns){
                complain("none of " + step.text + " can learn " + step.item + " (starter " + starter + ")");
            }
        }
        break;
    case StepType::USE:
        look_up([&]{ m_game.item(step.item); });
        if (step.map.empty()){
            for (const std::string& word : words_of(step.text)){
                if (word != "LEAD"){
                    look_up([&]{ m_game.species(word); });
                }
            }
            if (step.text.empty()){
                complain("on whom?");
            }
        }else if (person == nullptr && (step.x < 0 || !beside(step.map, step.x, step.y))){
            complain("nobody can stand beside " + place_words(step));
        }
        break;
    case StepType::CATCH:
    case StepType::TRAIN:{
        if (step.x < 0 || m_game.floor(step.map, step.x, step.y) != Game::Floor::WILD){
            //  On the water they come too.
            if (step.x < 0 || m_game.floor(step.map, step.x, step.y) != Game::Floor::WATER){
                complain("no grass or cave floor on " + place_words(step));
            }
        }
        const std::vector<std::string> wanted = words_of(step.type == StepType::CATCH ? step.text : "");
        for (const std::string& edition : editions_of(step)){
            const std::vector<Game::Wild> wild = m_game.wild(step.map, edition);
            if (wild.empty()){
                complain("no wild Pokemon in " + step.map + " (" + edition + ")");
                continue;
            }
            if (step.type == StepType::CATCH && std::none_of(wild.begin(), wild.end(), [&](const Game::Wild& one){
                return std::find(wanted.begin(), wanted.end(), one.species) != wanted.end();
            })){
                complain("no " + step.text + " in " + step.map + " (" + edition + ")");
            }
        }
        for (const std::string& word : wanted){
            look_up([&]{ m_game.species(word); });
        }
        if (step.type == StepType::TRAIN && (step.a < 2 || step.a > 100)){
            complain("to which level?");
        }
        break;
    }
    case StepType::FIELD:{
        if (flies){
            look_up([&]{
                if (m_game.generation() == 1){
                    m_game.town(step.map);
                }
            });
            break;
        }
        std::string constant = step.text;
        std::replace(constant.begin(), constant.end(), ' ', '_');
        look_up([&]{ m_game.move(constant); });
        if (step.text == "CUT" && !m_game.tree(step.map, step.x, step.y)){
            complain("no small tree on " + place_words(step));
        }
        if (step.text == "SURF" && (step.x < 0 || m_game.floor(step.map, step.x, step.y) != Game::Floor::WATER)){
            complain("no water on " + place_words(step));
        }
        if (step.text == "STRENGTH" && person == nullptr){
            complain("which boulder?");
        }
        if (person == nullptr && step.x >= 0 && !beside(step.map, step.x, step.y)){
            complain("nobody can stand beside " + place_words(step));
        }
        break;
    }
    case StepType::ELEVATOR:
        if (step.text.empty()){
            complain("to which floor?");
        }
        break;
    case StepType::LEAD:
        for (const std::string& word : words_of(step.text)){
            if (word != "LEAD"){
                look_up([&]{ m_game.species(word); });
            }
        }
        if (step.text.empty()){
            complain("who?");
        }
        if (step.text != "LEAD" && step.text.find('|') == std::string::npos){
            for (const std::string& starter : starters_of(step)){
                m_first[starter] = step.text;
            }
        }
        break;
    case StepType::CHOOSE:
        if (step.text.empty()){
            complain("choose what?");
        }
        break;
    case StepType::HEAL:
    case StepType::SAVE:
    case StepType::PUZZLE:
        break;
    }

    //  A step with a machine, a level or a species says itself how it is done.
    check_done(step.condition, flies ? "" : step.map.empty() ? last_map : step.map, "");
}

void Checker::check_segment(const Segment& segment){
    m_where = segment.id;
    if (chapter_of(segment.id) < 0){
        complain("an id looks like C1_03_BROCK");
    }else if (chapter_of(segment.id) != segment.chapter){
        complain("it is in chapter " + std::to_string(segment.chapter));
    }
    if (segment.chapter < 0 || (size_t)segment.chapter >= m_story.chapters.size()){
        complain("no chapter " + std::to_string(segment.chapter));
    }
    if (segment.title.empty()){
        complain("no title");
    }
    if (segment.steps.empty()){
        complain("no steps");
    }
    if (segment.condition.groups.empty()){
        complain("no condition that shows that the segment is done");
    }
    check_done(segment.condition, "", "");
    //  The segment's own conditions: something in it has to do them.
    std::set<std::string> maps;
    for (const Step& step : segment.steps){
        if (!step.map.empty()){
            maps.insert(step.map);
        }
    }
    bool can = segment.condition.groups.empty();
    std::string problem;
    for (const std::vector<Cond>& group : segment.condition.groups){
        bool all = true;
        for (const Cond& condition : group){
            bool one = false;
            for (const std::string& map : maps){
                std::string ignored;
                look_up([&]{ one = one || can_be(map, {condition}, ignored); });
            }
            if (!one){
                all = false;
                problem = condition_words(condition);
            }
        }
        can = can || all;
    }
    if (!can && !segment.steps.empty()){
        complain("no step of it goes where this comes true: " + problem);
    }

    if (segment.train_map.empty()){
        complain("no place to train");
    }else if (look_up([&]{ m_game.map(segment.train_map); })){
        if (m_reached.find(segment.train_map) == m_reached.end()){
            complain("no way leads to " + segment.train_map);
        }
        if (m_game.floor(segment.train_map, segment.train_x, segment.train_y) != Game::Floor::WILD){
            complain(
                "no grass or cave floor to train on " + segment.train_map + " (" + std::to_string(segment.train_x) + ", " +
                std::to_string(segment.train_y) + ")"
            );
        }
        for (const std::string& edition : m_game.editions()){
            if (m_game.wild(segment.train_map, edition).empty()){
                complain("no wild Pokemon in " + segment.train_map + " (" + edition + ")");
            }
        }
    }

    std::string last_map;
    for (size_t c = 0; c < segment.steps.size(); c++){
        const Step& step = segment.steps[c];
        m_where = segment.id + ", step " + std::to_string(c + 1) + " (" + (step.say.empty() ? step_words(step) : step.say) + ")";
        check_step(step, last_map);
        last_map = step.map.empty() ? last_map : step.map;
    }
}

std::vector<std::string> Checker::run(){
    reach();
    m_where = m_story.name;
    if (m_story.starters.empty() || m_story.starters.size() > 3){
        complain("one to three starters");
    }
    for (const std::string& starter : m_story.starters){
        look_up([&]{ m_game.species(starter); });
    }
    if (m_story.editions.empty() || m_story.editions.size() > 3){
        complain("one to three editions");
    }
    for (const std::string& edition : m_story.editions){
        const std::vector<std::string> all = m_game.editions();
        if (std::find(all.begin(), all.end(), edition) == all.end()){
            complain("the game has no edition " + edition);
            return m_complaints;
        }
    }
    std::set<std::string> ids;
    int chapter = 0;
    for (const Segment& segment : m_story.segments){
        if (!ids.insert(segment.id).second){
            m_where = segment.id;
            complain("there are two of this id");
        }
        //  "C2_01": a number of its own, also when the words after it differ.
        const std::string number = segment.id.substr(0, segment.id.find('_', std::min(segment.id.size(), segment.id.find('_') + 1)));
        if (!ids.insert("number " + number).second){
            m_where = segment.id;
            complain("there is another " + number);
        }
        if (segment.chapter < chapter){
            m_where = segment.id;
            complain("after a segment of chapter " + std::to_string(chapter));
        }
        chapter = segment.chapter;
        check_segment(segment);
    }
    m_where = m_story.name;
    for (size_t c = 0; c < m_story.chapters.size(); c++){
        if (std::none_of(m_story.segments.begin(), m_story.segments.end(), [&](const Segment& one){ return one.chapter == (int)c; })){
            complain("nothing in chapter " + std::to_string(c));
        }
    }
    return m_complaints;
}

}


std::vector<std::string> check_story(const Game& game, const Story& story){
    return Checker(game, story).run();
}


}
