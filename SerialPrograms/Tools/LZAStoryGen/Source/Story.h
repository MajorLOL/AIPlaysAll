/*  Legends: Z-A Story Generator: the story
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Reads the story that is written by hand in Story/ (README.md says what is
 *  in it), checks its ways on the map of the city, and writes the plan that
 *  the program plays by and the chapters of the guide.
 *
 */

#ifndef PokemonAutomation_LZAStoryGen_Story_H
#define PokemonAutomation_LZAStoryGen_Story_H

#include <optional>
#include <string>
#include <vector>
#include "City.h"

namespace PokemonAutomation{
namespace LZAStoryGen{


struct Step{
    enum class Kind{ WALK, LINE, ROOF, CLIMB, LIFT, DROP, GLIDE, HIT, PRESS };

    Kind kind = Kind::WALK;
    Place place;
    //  CLIMB: which way the player looks. The city's, when the story does not
    //  say it.
    std::optional<double> degrees;
    //  CLIMB: false for a ladder that the map does not have.
    bool mapped = true;
    //  False when the story's text of it did not read.
    bool whole = true;
};
using Way = std::vector<Step>;

const char* name_of(Step::Kind kind);

//  What to take in a menu.
struct Row{
    int row = 1;
    //  Only in a menu of so many rows; 0 = in the next menu, whatever it is.
    int of = 0;
};

//  What the donuts for a portal have to be.
struct Donuts{
    int count = 0;
    //  At least.
    int stars = 0;
    //  The most that the story allows in one donut by then.
    int berries = 0;
    //  The recipe of one that the story asks for.
    std::string special;
};

struct Part{
    enum class Kind{ TALK, POINTS, CATCH, BEAT, DONUTS, SURVEY, ARENA };

    std::string name;
    std::optional<Place> at;
    Kind kind = Kind::TALK;
    bool marker = true;
    bool side = false;
    //  CATCH: it walks around there.
    bool wild = false;
    std::vector<int> after;
    std::vector<Way> ways;
    std::vector<Row> rows;
    //  DONUTS, SURVEY, ARENA.
    std::optional<Donuts> donuts;
    //  SURVEY.
    int points = 0;
    std::string by_hand;
    std::string guide;
    bool not_sure = false;
};

struct Mission{
    //  The file that it was read from.
    std::string file;
    int number = 0;
    //  What the game calls it; "Main Mission" and its number when the file does
    //  not tell.
    std::string name;
    std::string title;
    int level = 0;
    std::vector<std::string> before;
    std::vector<Part> parts;
};


//  Everything that is wrong, so that one run tells all of it.
class Mistakes{
public:
    void add(const std::string& file, int mission, const std::string& part, const std::string& what);
    void add(const Mission& mission, const Part& part, const std::string& what);

    const std::vector<std::string>& lines() const{
        return m_lines;
    }

private:
    std::vector<std::string> m_lines;
};


//  The files `folder`/`prefix`-*.json, in the order of their missions.
std::vector<Mission> read_story(const std::string& folder, const std::string& prefix, Mistakes& mistakes);

//  Checks that the missions that a part waits for are there and can come first.
void check_order(const std::vector<Mission>& missions, Mistakes& mistakes);

//  Checks every place and way, and gives the ladders the place and the
//  direction of the city. Returns a line for each way: how far it is through
//  the streets.
std::vector<std::string> check_ways(std::vector<Mission>& missions, const City& city, Mistakes& mistakes);

//  What the program reads. `prefix`: of the files that it comes from.
std::string plan_text(const std::vector<Mission>& missions, const std::string& prefix);

//  `guide` with the chapters between its two marks written again. Throws when
//  the marks are not there.
std::string with_chapters(const std::string& guide, const std::vector<Mission>& missions);



}
}
#endif
