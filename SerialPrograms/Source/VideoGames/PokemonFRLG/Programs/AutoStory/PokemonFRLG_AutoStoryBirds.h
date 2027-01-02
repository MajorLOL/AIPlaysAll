/*  FRLG AutoStory: Zapdos and Articuno before the Elite Four
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The option "Zapdos and Articuno before the Elite Four" (experimental): the
 *  two birds that the story catches after the first League anyway (chapter 11)
 *  are caught in chapter 7, right after Sabrina, and fight in the League. They
 *  come at level 50 for nothing but their catch, and take the place of the
 *  levels VOLTORB, EEVEE and LAPRAS would get for it in Victory Road, some
 *  seven hours of training.
 *
 *  The generator writes the trip (SKIP_UNLESS_BIRD, segment C7_06_EARLY_BIRDS)
 *  and what changes into the GRIND steps of the League (BIRDS_TRAINING in
 *  SerialPrograms/Tools/FRLGStoryGen/Source/Spec_Base.cpp; the numbers are from
 *  its battle simulation). This is the rest: which party places they take, and
 *  who fights in the League with them. Without the birds in those places (the
 *  balls ran out, or ZAPDOS was not caught in many tries) the team trains and
 *  fights as always. ARTICUNO cannot be left once the program stands in front of
 *  it: the boulders on the way are down for good, and chapter 11 would look for
 *  them. After 26 tries the program stops there.
 *
 *  Pure, for the test.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_AutoStoryBirds_H
#define PokemonAutomation_PokemonFRLG_AutoStoryBirds_H

#include <algorithm>
#include <set>
#include <string>
#include <vector>
#include "PokemonFRLG_AutoStoryBattle.h"
#include "PokemonFRLG_AutoStoryDex.h"
#include "PokemonFRLG_AutoStoryScript.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  The segment that catches them.
constexpr const char* STORY_BIRDS_SEGMENT = "C7_06_EARLY_BIRDS";

//  The party places (1 to 6) the birds take when they are caught there; 0: it
//  goes to the PC. Squirtle's team has one place left (ODDISH's line is in it as
//  the Cut helper): ZAPDOS. "helper_last": that one is behind the team now
//  (PokemonFRLG_AutoStoryCutHelper.h), and ZAPDOS one place further to the front.
struct StoryBirdPlaces{
    int zapdos = 0;
    int articuno = 0;
};
inline StoryBirdPlaces story_bird_places(const std::string& starter, bool helper_last = false){
    return starter == "SQUIRTLE" ? StoryBirdPlaces{helper_last ? 5 : 6, 0} : StoryBirdPlaces{5, 6};
}

//  Is the segment that catches them this one, or still ahead?
inline bool story_birds_to_come(const StoryScript& script, const StorySegment& segment){
    for (size_t s = script.segment_count; s-- > 0;){
        if (std::string(script.segments[s].id) == STORY_BIRDS_SEGMENT){
            return segment.first_step <= script.segments[s].first_step;
        }
    }
    return false;
}

//  "team": how many the story's own team has (ZAPDOS is one of them with
//  Bulbasaur and Squirtle). How many places in the party a shiny must leave free
//  besides, until the birds had their turn.
inline int story_bird_places_to_keep(const std::string& starter, int team){
    const StoryBirdPlaces places = story_bird_places(starter);
    return std::max(0, std::max(places.zapdos, places.articuno) - team);
}

//  After so many lost Leagues with the birds, everybody trains as without them.
//  (One: the balls took most of the money for a second try, and with some 9 FULL
//  RESTOREs the birds alone win half of what a trained team does: Charmander 48
//  and 99 in 100. Counted in a run: a new start tries it with the birds again.)
constexpr int STORY_BIRDS_LOSSES = 1;

//  The segment that catches them, continued from the save in front of step "from":
//  the trip that step is in ("slug", "last": its last step), and where the way
//  home goes on when the trip is given up ("home"). That is known from a save at
//  a nurse in front of the bird's battle: behind the next visit to the same
//  nurse, on the way back. The battle is left out then, and the walks fit.
struct StoryBirdTrip{
    std::string slug;       //  "": in none of them
    size_t last = 0;
    size_t home = 0;        //  0: no way home is known from this save
};
inline StoryBirdTrip story_bird_trip(const StoryScript& script, const StorySegment& segment, size_t from){
    StoryBirdTrip trip;
    if (std::string(segment.id) != STORY_BIRDS_SEGMENT){
        return trip;
    }
    for (size_t k = 0; k < from && k < segment.step_count; k++){
        const StoryStep& check = script.step(segment, k);
        const size_t last = k + (size_t)std::max(0, (int)check.p0);
        if (check.type == StepType::SKIP_UNLESS_BIRD && check.p1 == 0 && from <= last && last < segment.step_count){
            trip.slug = check.text;
            trip.last = last;
        }
    }
    if (trip.slug.empty() || script.step(segment, from - 1).type != StepType::HEAL){
        return trip;
    }
    const std::string nurse = script.step(segment, from - 1).label;
    bool battle = false;
    for (size_t k = from; k < trip.last; k++){
        const StoryStep& step = script.step(segment, k);
        battle |= step.type == StepType::BATTLE && step.p1 == 2;
        if (battle && step.type == StepType::HEAL && nurse == step.label){
            trip.home = k + 1;
            break;
        }
    }
    return trip;
}

//  The bird that was caught early with this battle ("label"), "" for any other
//  battle: chapter 11 catches the same two, and is passed over for this one.
inline std::string story_early_bird(const StorySegment& segment, const std::string& label){
    if (std::string(segment.id) != STORY_BIRDS_SEGMENT){
        return std::string();
    }
    return label == "Zapdos" ? "zapdos" : label == "Articuno" ? "articuno" : "";
}

//  Which birds this game caught early, by the files of the program's last save.
//  "birds": "<starter> <slug>,<slug>"; "save": "<starter> <segment> <step>",
//  written with it; the run starts at "segment", "step" (from 1). At any other
//  place the start was chosen by hand, and the files may be of another
//  playthrough: none is known then (the party tells, where it matters).
inline std::set<std::string> story_birds_in_files(
    const std::string& birds, const std::string& save,
    const std::string& starter, const std::string& segment, size_t step
){
    std::set<std::string> ret;
    const std::string place = starter + " " + segment + " " + std::to_string(step);
    if (birds.rfind(starter + " ", 0) != 0 || save.rfind(place, 0) != 0 ||
        (save.size() > place.size() && save[place.size()] >= '0' && save[place.size()] <= '9')
    ){
        return ret;
    }
    for (const char* slug : {"zapdos", "articuno"}){
        if (birds.find(slug) != std::string::npos){
            ret.insert(slug);
        }
    }
    return ret;
}

//  Does a training go by whether the birds are in the party? (Then the party is
//  looked at in front of it, once in a run.)
inline bool story_birds_change(const StoryStep& step){
    return step.type == StepType::GRIND &&
        ((step.p4 & 0x1800) != 0 || (step.p2 <= 1 && step.p3 > 0));
}

//  The team of the League with the birds in it. "team": the story's own, or the
//  one of the "Short story" (its strengths are the same or higher). The lead is
//  some 25 levels above the others: it counts for more, so that they only come
//  in where it is weak. Venusaur attacks with EARTHQUAKE too then.
//  "sixth_away": another Pokemon is in the sixth place (a round for experience).
//  "helper_last": as for story_bird_places().
inline std::vector<StoryTeamMember> story_birds_team(
    std::vector<StoryTeamMember> team, const std::string& starter, bool sixth_away = false, bool helper_last = false
){
    using Type = AutoStoryDex::Type;
    const StoryBirdPlaces places = story_bird_places(starter, helper_last);
    if (team.empty()){
        return team;
    }
    if (starter != "SQUIRTLE"){
        team[0].strength = std::max(team[0].strength, 3.0);
    }
    if (starter == "BULBASAUR"){
        team[0].attacks = {Type::GRASS, Type::GROUND, Type::NORMAL};
    }
    auto put = [&](int place, StoryTeamMember bird){
        const size_t index = (size_t)place - 1;
        if (place <= 0 || (place == 6 && sixth_away) || index > team.size()){
            return;
        }
        if (index == team.size()){
            team.push_back(std::move(bird));
        }else{
            team[index] = std::move(bird);
        }
    };
    put(places.zapdos, {{"zapdos"}, Type::ELECTRIC, Type::FLYING, {Type::ELECTRIC, Type::FLYING}, 1.0, true});
    put(places.articuno, {{"articuno"}, Type::ICE, Type::FLYING, {Type::ICE}, 1.0, true});
    return team;
}


}
}
}
#endif
