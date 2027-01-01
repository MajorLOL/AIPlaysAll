/*  Game Boy Story Generator: how a story is written down
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Spec.h"

namespace GBStoryGen{

namespace Story_ = PokemonAutomation::AIPlaysAll::GameBoyStory;


namespace{

Cond condition(What what, const std::string& name, int number = 0){
    Cond ret;
    ret.what = what;
    ret.name = name;
    ret.number = number;
    return ret;
}
Step step(StepType type, const std::string& map = "", int x = -1, int y = -1){
    Step ret;
    ret.type = type;
    ret.map = map;
    ret.x = x;
    ret.y = y;
    return ret;
}

}


Cond event(const std::string& name){ return condition(What::EVENT, name); }
Cond gone(const std::string& name){ return condition(What::GONE, name); }
Cond item(const std::string& name, int count){ return condition(What::ITEM, name, count); }
Cond badge(const std::string& name){ return condition(What::BADGE, name); }
Cond on_map(const std::string& name){ return condition(What::MAP, name); }
Cond species(const std::string& name){ return condition(What::SPECIES, name); }
Cond knows(const std::string& move){ return condition(What::MOVE, move); }
Cond level(int level){ return condition(What::LEVEL, "", level); }
Cond town(const std::string& name){ return condition(What::TOWN, name); }
Cond money(int hundreds){ return condition(What::MONEY, "", hundreds); }
Cond hall(){ return condition(What::HALL, ""); }
Cond team(int size){ return condition(What::TEAM, "", size); }


Step& Step::optional(){
    flags |= Story_::STEP_OPTIONAL;
    return *this;
}
Step& Step::catches(){
    flags |= Story_::STEP_CATCH;
    return *this;
}
Step& Step::no_center(){
    flags |= Story_::STEP_NO_CENTER;
    return *this;
}
Step& Step::fights(){
    flags |= Story_::STEP_FIGHT_WILD;
    return *this;
}
Step& Step::once(){
    flags |= Story_::STEP_ONCE;
    return *this;
}
Step& Step::still(){
    flags |= Story_::STEP_STILL;
    return *this;
}


Step walk(const std::string& map, int x, int y){
    return step(StepType::WALK, map, x, y);
}
Step walk_to_map(const std::string& map){
    //  Being there is the whole of it. Within its segment only: the story goes on
    //  to other maps.
    return step(StepType::WALK, map).once();
}
Step talk(const std::string& map, const std::string& person){
    Step ret = step(StepType::TALK, map);
    ret.person = person;
    return ret;
}
Step talk(const std::string& map, int person_number){
    Step ret = step(StepType::TALK, map);
    ret.person_number = person_number;
    return ret;
}
Step talk_at(const std::string& map, int x, int y){
    return step(StepType::TALK, map, x, y);
}
Step heal(){
    return step(StepType::HEAL).once().label("Heal the team");
}
Step buy(const std::string& map, const std::string& clerk, const std::string& what, int until, int keep_hundreds){
    Step ret = step(StepType::BUY, map);
    ret.person = clerk;
    ret.item = what;
    ret.b = until;
    ret.c = keep_hundreds;
    return ret.once();
}
Step sell(const std::string& map, const std::string& clerk, const std::string& what){
    Step ret = step(StepType::SELL, map);
    ret.person = clerk;
    ret.item = what;
    return ret.once();
}
Step teach(const std::string& machine, const std::string& who){
    Step ret = step(StepType::TEACH);
    ret.item = machine;
    ret.text = who;
    //  "TM_BUBBLEBEAM" teaches BUBBLEBEAM.
    return ret.done(knows(machine.size() > 3 ? machine.substr(3) : machine));
}
Step use(const std::string& what, const std::string& who){
    Step ret = step(StepType::USE);
    ret.item = what;
    ret.text = who;
    return ret;
}
Step use_at(const std::string& what, const std::string& map, int x, int y){
    Step ret = step(StepType::USE, map, x, y);
    ret.item = what;
    return ret;
}
Step use_at(const std::string& what, const std::string& map, const std::string& person){
    Step ret = step(StepType::USE, map);
    ret.item = what;
    ret.person = person;
    return ret;
}
Step catch_wild(const std::string& map, int x, int y, const std::string& which){
    Step ret = step(StepType::CATCH, map, x, y);
    ret.text = which;
    ret.a = 1;
    //  Any of them will do.
    std::string one;
    for (const char c : which + "|"){
        if (c != '|'){
            one += c;
            continue;
        }
        if (!one.empty()){
            ret.condition.groups.push_back({species(one)});
        }
        one.clear();
    }
    return ret;
}
Step train(int to_level, const std::string& map, int x, int y){
    Step ret = step(StepType::TRAIN, map, x, y);
    ret.a = to_level;
    return ret.done(level(to_level));
}
Step field(const std::string& move, const std::string& map, int x, int y){
    Step ret = step(StepType::FIELD, map, x, y);
    ret.text = move;
    return ret;
}
Step fly(const std::string& town_map){
    Step ret = step(StepType::FIELD);
    ret.text = "FLY";
    //  Where to: its number goes into "a".
    ret.map = town_map;
    return ret.once();
}
Step push(const std::string& map, const std::string& boulder, int to_x, int to_y){
    Step ret = step(StepType::FIELD, map);
    ret.text = "STRENGTH";
    ret.person = boulder;
    ret.a = to_x;
    ret.b = to_y;
    return ret;
}
Step elevator(const std::string& map, const std::string& floor){
    Step ret = step(StepType::ELEVATOR, map);
    ret.text = floor;
    return ret.once();
}
Step lead(const std::string& who){
    Step ret = step(StepType::LEAD);
    ret.text = who;
    return ret.once();
}
Step choose(const std::string& words){
    Step ret = step(StepType::CHOOSE);
    ret.text = words;
    return ret.once();
}
Step puzzle(Puzzle which, const std::string& map, int x, int y, int b){
    Step ret = step(StepType::PUZZLE, map, x, y);
    ret.a = (int)which;
    ret.b = b;
    return ret;
}

Segment segment(const std::string& id, const std::string& title){
    Segment ret;
    ret.id = id;
    ret.title = title;
    return ret;
}


}
