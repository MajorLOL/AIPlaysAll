/*  PokemonLZA - The plan of the story
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Per main mission the places where the story goes on, the ways to them that
 *  the minimap does not show, and what the menus there want. Written by
 *  SerialPrograms/Tools/LZAStoryGen, whose README.md explains it.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_StoryPlan_H
#define PokemonAutomation_PokemonLZA_StoryPlan_H

#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "PokemonLZA_CityMap.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


//  The files of StoryPlan/, name and text (cmake/EmbedTextFiles.cmake).
const std::vector<std::pair<std::string, std::string>>& lza_story_plan_json();


struct PlanStep{
    enum class Kind{
        WALK,       //  Through the streets.
        LINE,       //  Straight on, over ground that the map draws as a building.
        ROOF,       //  Straight on, on a roof.
        CLIMB,      //  Up the ladder in front of `place`.
        LIFT,       //  With the Holovator at `place`.
        DROP,       //  Off the edge; the player lands at `place`.
        GLIDE,      //  Off the edge and through the air to `place`.
        HIT,        //  Something at `place` that a move breaks.
        PRESS,      //  A at `place`, whatever the screen shows.
    };
    Kind kind = Kind::WALK;
    CityPoint place;
    //  CLIMB: which way the player looks while climbing, 0 = north.
    double degrees = 0;
};
using PlanWay = std::vector<PlanStep>;

//  What to take in a menu.
struct PlanRow{
    int row = 0;    //  0 = the first.
    //  Only in a menu of so many rows; 0 = in the next menu, whatever it is.
    int of = 0;
};

//  What the donuts for a portal to Hyperspace have to be.
struct PlanDonuts{
    int count = 1;
    //  At least.
    int stars = 0;
    //  The most that the story allows in one donut by then.
    int berries = 8;
    //  The recipe of one that the story asks for: "bad-dreams", "omega", "alpha"
    //  or "delta". Empty: any donut.
    std::string special;
    //  Those that the story asks for later: their berries stay in the bag. Not
    //  from the plan but from StoryGuide::donuts_to_come().
    std::vector<std::string> keep = {};
};

//  A place where the story goes on.
struct PlanPart{
    enum class Kind{
        TALK,       //  A talk, a film or a battle begins there.
        POINTS,     //  Battles in the Z-A Royale, until the game shows the mission again.
        CATCH,      //  The Pokemon there is to be caught.
        BEAT,       //  The wild Pokemon there is to be beaten. It does not talk first.
        DONUTS,     //  Ansha makes some in the hotel there.
        SURVEY,     //  Tasks in Hyperspace, until the survey has its points.
        ARENA,      //  A portal is there, and the Pokemon behind it is to be caught.
    };
    int mission = 0;
    std::string name;
    Kind kind = Kind::TALK;
    //  Only POINTS and SURVEY have none.
    std::optional<CityPoint> place;
    //  The game's marker leads there.
    bool marker = true;
    //  Of a side mission.
    bool side = false;
    //  CATCH: it walks around there, or behind the door there when the marker
    //  leads to it. Otherwise it is one of the story, which talks first.
    bool wild = false;
    //  The main missions that come before it, in any order: this one goes on
    //  when they are all done.
    std::vector<int> after;
    //  The first is tried first. None: through the streets.
    std::vector<PlanWay> ways;
    //  The rows to take in the menus there, one after the other. Fewer than there
    //  are menus: not known.
    std::vector<PlanRow> rows;
    //  DONUTS: these. SURVEY, ARENA: to get in with.
    std::optional<PlanDonuts> donuts;
    //  SURVEY: so many.
    int points = 0;
    //  What the player has to do when the program does not get past it.
    std::string by_hand;
};

struct PlanMission{
    int number = 0;
    //  What the game calls it, such as "Main Mission 12".
    std::string name;
    std::string title;
    //  The highest level among the opponents; 0 = not known.
    int level = 0;
    //  Its parts in StoryPlan::parts(): from the first up to the one after the last.
    size_t begin = 0;
    size_t end = 0;
};


class StoryPlan{
public:
    //  Throws ParseException for a file that is not whole.
    explicit StoryPlan(const std::string& json);

    //  Built into the program: the main story, and that of the expansion.
    static const StoryPlan& instance();
    static const StoryPlan& mega_dimension();

    //  Mission by mission.
    const std::vector<PlanPart>& parts() const{
        return m_parts;
    }
    //  The numbers of the parts as the story plays them: a mission can wait
    //  halfway for others.
    const std::vector<size_t>& order() const{
        return m_order;
    }
    //  The place of a part in order().
    size_t turn_of(size_t part) const{
        return m_turns[part];
    }
    const std::vector<PlanMission>& missions() const{
        return m_missions;
    }
    //  None for a number that the plan does not have.
    const PlanMission* mission(int number) const;
    //  The missions that `number` waits for halfway, or those that come before
    //  or after it in any order.
    std::vector<int> others_of(int number) const;

private:
    void find_order();

    std::vector<PlanPart> m_parts;
    std::vector<PlanMission> m_missions;
    std::vector<size_t> m_order;
    std::vector<size_t> m_turns;
};



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
