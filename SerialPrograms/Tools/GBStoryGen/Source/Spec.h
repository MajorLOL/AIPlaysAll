/*  Game Boy Story Generator: how a story is written down
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The stories (Spec_RedBlue.cpp, Spec_Yellow.cpp, Spec_GoldSilver.cpp,
 *  Spec_Crystal.cpp and what they share) are lists of chapters, segments and
 *  steps by the names of the disassemblies: "VIRIDIAN_MART", "EVENT_BEAT_BROCK",
 *  "OAKS_PARCEL". Check.cpp looks everything up and complains about what is not
 *  there; Write.cpp writes the tables of the program
 *  (SerialPrograms/Source/AIPlaysAll/GameBoyStory/) and the guides.
 *
 *  What each kind of step does is told in GameBoyStory_Script.h.
 *
 *      segment("C1_03_BROCK", "Defeat Brock (Boulder Badge)")
 *          .done(badge("BOULDER"))
 *          .train("VIRIDIAN_FOREST", 6, 12)
 *          .add(heal())
 *          .add(talk("PEWTER_GYM", "BROCK").label("Brock").done(event("EVENT_BEAT_BROCK")))
 *
 *  Plain C++20, no Qt.
 *
 */

#ifndef GBStoryGen_Spec_H
#define GBStoryGen_Spec_H

#include <initializer_list>
#include <string>
#include <vector>
#include "../../../Source/AIPlaysAll/GameBoyStory/GameBoyStory_Script.h"

namespace GBStoryGen{

using PokemonAutomation::AIPlaysAll::GameBoyStory::Puzzle;
using PokemonAutomation::AIPlaysAll::GameBoyStory::StepType;
using PokemonAutomation::AIPlaysAll::GameBoyStory::What;


struct Cond{
    What what = What::EVENT;
    bool is_not = false;
    std::string name;       //  Of the event, item, map, ... ("" when only the number counts)
    int number = 0;         //  Of the level, the money (in hundreds), the team; the count of an item
    Cond operator!() const{ Cond ret = *this; ret.is_not = !is_not; return ret; }
};
//  The names are those of the disassemblies' constants (constants/*.asm).
Cond event(const std::string& name);                    //  EVENT_BEAT_BROCK
Cond gone(const std::string& name);                     //  Gen 1: HS_/TOGGLE_ name; Gen 2: the event flag of the object
Cond item(const std::string& name, int count = 1);      //  POTION, HM_CUT ("TM_..", "HM_.." as in the disassembly)
Cond badge(const std::string& name);                    //  BOULDER ... EARTH; ZEPHYR ... RISING, BOULDER ... EARTH
Cond on_map(const std::string& name);                   //  VIRIDIAN_CITY
Cond species(const std::string& name);                  //  PIDGEY: also PIDGEOTTO
Cond knows(const std::string& move);                    //  CUT: anybody in the team
Cond level(int level);                                  //  Of the first one
Cond town(const std::string& name);                     //  Gen 1: the map (VIRIDIAN_CITY); Gen 2: SPAWN_VIOLET
Cond money(int hundreds);
Cond hall();
Cond team(int size);


//  One of the groups has to hold, all of it.
struct Done{
    std::vector<std::vector<Cond>> groups;
    Done() = default;
    Done(const Cond& one) : groups{{one}}{}
    Done(std::initializer_list<Cond> all) : groups{std::vector<Cond>(all)}{}
};
//  either({a, b}, c): a and b, or c.
template <typename... Args> Done either(const Args&... args){
    Done ret;
    for (const Done& one : {Done(args)...}){
        ret.groups.insert(ret.groups.end(), one.groups.begin(), one.groups.end());
    }
    return ret;
}


struct Step{
    StepType type = StepType::WALK;
    std::string map;
    int x = -1;
    int y = -1;
    std::string person;     //  The constant or the script label of the object in the disassembly; "": none
    int person_number = 0;  //  Or its number (1 = the first)
    std::string item;       //  BUY, SELL, TEACH, USE
    int a = 0;              //  What the kind of step says about a, b and c where they are plain numbers
    int b = 0;
    int c = 0;
    std::string text;
    std::string say;        //  The label
    std::vector<std::string> starters;  //  Empty: for all
    std::vector<std::string> editions;  //  Empty: for all ("Red", "Blue", "Gold", "Silver")
    int flags = 0;
    Done condition;

    Step& done(const Done& d){ condition = d; return *this; }
    //  Buying, teaching, training, catching, FLY and the like get one by themselves.
    Step& label(const std::string& l){ say = l; return *this; }
    //  What is answered when the game asks something: "YES", "NO|YES", "HELIX FOSSIL|NO".
    Step& answers(const std::string& words){ text = words; return *this; }
    Step& only(const std::vector<std::string>& s){ starters = s; return *this; }
    Step& edition(const std::vector<std::string>& e){ editions = e; return *this; }
    Step& optional();       //  STEP_OPTIONAL
    Step& catches();        //  STEP_CATCH
    Step& no_center();      //  STEP_NO_CENTER
    Step& fights();         //  STEP_FIGHT_WILD
    Step& once();           //  STEP_ONCE
    Step& still();          //  STEP_STILL
};

Step walk(const std::string& map, int x, int y);
Step walk_to_map(const std::string& map);               //  Anywhere on it
Step talk(const std::string& map, const std::string& person);
Step talk(const std::string& map, int person_number);
Step talk_at(const std::string& map, int x, int y);     //  To a sign, a machine, a hidden thing
Step heal();
Step buy(const std::string& map, const std::string& clerk, const std::string& item, int until, int keep_hundreds = 0);
Step sell(const std::string& map, const std::string& clerk, const std::string& item);
Step teach(const std::string& machine, const std::string& who);     //  "LEAD|PARAS"
Step use(const std::string& item, const std::string& who);
Step use_at(const std::string& item, const std::string& map, int x, int y);
Step use_at(const std::string& item, const std::string& map, const std::string& person);
Step catch_wild(const std::string& map, int x, int y, const std::string& species);
Step train(int level, const std::string& map, int x, int y);
Step field(const std::string& move, const std::string& map, int x, int y);
Step fly(const std::string& town_map);
Step push(const std::string& map, const std::string& boulder, int to_x, int to_y);     //  With STRENGTH
Step elevator(const std::string& map, const std::string& floor);
Step lead(const std::string& who);
Step choose(const std::string& words);
Step puzzle(Puzzle which, const std::string& map, int x = -1, int y = -1, int b = 0);


struct Segment{
    std::string id;
    std::string title;
    int chapter = 0;        //  Is taken from the id.
    Done condition;
    std::string train_map;
    int train_x = -1;
    int train_y = -1;
    std::vector<Step> steps;
    //  For the guide: what a player should know about this part.
    std::string note;

    Segment& done(const Done& d){ condition = d; return *this; }
    Segment& train(const std::string& map, int x, int y){ train_map = map; train_x = x; train_y = y; return *this; }
    Segment& add(const Step& step){ steps.push_back(step); return *this; }
    Segment& add(const std::vector<Step>& more){ steps.insert(steps.end(), more.begin(), more.end()); return *this; }
    Segment& tell(const std::string& text){ note = text; return *this; }
};
Segment segment(const std::string& id, const std::string& title);


struct Story{
    std::string name;                       //  "RED_BLUE": of the StoryScript constant in the header
    std::string game;                       //  "Pokemon Red and Blue"
    std::vector<std::string> starters;      //  At most three
    std::vector<std::string> editions;      //  At most three
    std::vector<std::string> badges;        //  "Boulder", ... in the order of the story
    std::vector<std::string> chapters;      //  Titles, from chapter 0
    std::vector<Segment> segments;          //  In order; Segment::chapter goes up
    std::vector<std::string> about;         //  For the guide: paragraphs about the team and the way it goes
};

Story red_blue_story();
Story yellow_story();
Story gold_silver_story();
Story crystal_story();


}
#endif
