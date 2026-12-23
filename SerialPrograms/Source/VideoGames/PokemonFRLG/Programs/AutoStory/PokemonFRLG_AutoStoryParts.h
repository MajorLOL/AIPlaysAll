/*  FRLG AutoStory: how its parts went, for "What failed"
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Part of AIPlaysAll. The parts that AutoStory tells to
 *  AIPlaysAll_PartCounts.h: each segment of the story, each place of the
 *  collection (its trip), each species that a place is looked at for, and
 *  each legendary Pokemon. December 2026: NIDORAN M was looked for 14.6
 *  hours, visit after visit, while the PC's boxes had one.
 *
 *  Pure, for the test.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_AutoStoryParts_H
#define PokemonAutomation_PokemonFRLG_AutoStoryParts_H

#include <map>
#include <set>
#include <string>
#include <vector>
#include "AIPlaysAll/AIPlaysAll_PartCounts.h"
#include "PokemonFRLG_AutoStoryPlaceList.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  "Catch NIDORAN-M"
inline std::string story_part_catch(const std::string& slug){
    std::string name = "Catch ";
    for (char ch : slug){
        name += ch >= 'a' && ch <= 'z' ? (char)(ch - 'a' + 'A') : ch;
    }
    return name;
}

//  The part of a place of the collection. The rounds of the Elite Four are
//  one part, whichever Pokemon rides along; and so are those that are trained
//  by level, and those that are walked with (after a save on the way the
//  segment no longer says which one it is).
inline std::string story_part_place(const std::string& place){
    const auto starts = [&](const std::string& start){
        return place.compare(0, start.size(), start) == 0;
    };
    return "Trip: " + (
        starts("the Elite Four for ") ? story_exp_rounds_place() :
        starts("raising ") ? story_levels_place() :
        starts("walking for ") ? story_friends_place() : place
    );
}

//  A species that is rare at its best place ("best_share" in 100 there; 0:
//  not known) stays away for several visits in a row by itself.
inline AIPlaysAll::PartCounts::Kind story_part_kind(int best_share){
    return best_share > 0 && best_share < 10 ? AIPlaysAll::PartCounts::Kind::LUCK : AIPlaysAll::PartCounts::Kind::NORMAL;
}

//  A visit with fewer battles says nothing about a species that did not come.
const int STORY_VISIT_BATTLES = 10;

struct StoryVisitPart{
    std::string slug;
    AIPlaysAll::PartCounts::Outcome outcome = AIPlaysAll::PartCounts::Outcome::NOTHING;
    std::string why;
};
//  A visit of a place ended: how it went for each species that it was looked
//  at for. "had"/"has": how many of it were caught before and after; "left":
//  what is still wanted. "no_sign": not having it says nothing (shiny only,
//  which takes thousands of battles; or the visit ended as there was enough).
inline std::vector<StoryVisitPart> story_visit_parts(
    const std::string& place, const std::set<std::string>& looked_for, const std::set<std::string>& left,
    const std::map<std::string, int>& had, const std::map<std::string, int>& has,
    int battles, bool no_sign, bool no_balls
){
    using AIPlaysAll::PartCounts::Outcome;
    const auto count = [](const std::map<std::string, int>& counts, const std::string& slug){
        const auto iter = counts.find(slug);
        return iter == counts.end() ? 0 : iter->second;
    };
    std::vector<StoryVisitPart> out;
    for (const std::string& slug : looked_for){
        StoryVisitPart part;
        part.slug = slug;
        if (left.count(slug) == 0 || count(has, slug) > count(had, slug)){
            part.outcome = Outcome::WORKED;
        }else if (no_balls){
            part.outcome = Outcome::FAILED;
            part.why = "no balls left at " + place;
        }else if (!no_sign && battles >= STORY_VISIT_BATTLES){
            part.outcome = Outcome::FAILED;
            part.why = "none caught in " + std::to_string(battles) + " battles at " + place;
        }
        out.push_back(part);
    }
    return out;
}


}
}
}
#endif
