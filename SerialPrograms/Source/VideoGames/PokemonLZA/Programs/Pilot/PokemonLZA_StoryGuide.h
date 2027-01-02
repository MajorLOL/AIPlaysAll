/*  PokemonLZA - Where the story is
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Keeps track of the part of the plan that the story is at. The game's marker
 *  tells: it stands at the place of a part. What the marker does not lead to,
 *  such as a side mission that has to come first, the plan does.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_StoryGuide_H
#define PokemonAutomation_PokemonLZA_StoryGuide_H

#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <vector>
#include "PokemonLZA_StoryPlan.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


class StoryGuide{
public:
    //  `plan` has to outlive this object. `mission`: the main mission that the
    //  story is at; 0 when nobody knows. How far that is the marker has to tell,
    //  unless the mission has just begun. `others_done`: StoryPlan::others_of()
    //  are done.
    explicit StoryGuide(const StoryPlan& plan, int mission = 0, bool just_begun = false, bool others_done = false);

    //  The game's marker stands at `marker`: the part of the story there, and
    //  the story is at it from now on. Null when the plan has none there.
    const PlanPart* marker_at(const CityPoint& marker);
    //  The same, but it only looks.
    const PlanPart* part_at(const CityPoint& marker) const;
    //  The game wants so many points in the survey that is on, so the story is
    //  at that one from now on. Null when the plan has none.
    const PlanPart* survey_of(int points);

    //  The next part, when the marker does not lead to it. Null: follow the marker.
    const PlanPart* on_its_own() const;
    //  The next part of this mission; null when it is not known.
    const PlanPart* next() const;
    //  `part` is done and the next one is in the same place, such as farther on
    //  in the same building. Null otherwise.
    const PlanPart* next_there(const PlanPart& part) const;
    //  No marker shows, so it cannot tell. The part after the one where something
    //  happened; the mission from its first part on when nothing better is known;
    //  the next mission when nothing is left of this one.
    void no_marker();
    //  Where the marker may stand, the likeliest place first.
    std::vector<CityPoint> likely_places() const;

    //  The story went on there: on to the next.
    void done(const PlanPart& part);
    //  It cannot be done: on to the next all the same.
    void skip(const PlanPart& part);
    //  A talk or a film was there. That ends a part without a marker, and one
    //  with a part after it that the marker does not lead to or that is at the
    //  same place. The marker tells the rest.
    void happened(const PlanPart& part);
    //  A battle there was lost, so it comes again.
    void not_done(const PlanPart& part);
    //  Nothing works at `part`. The story may be past it already, at another part
    //  in the same place: true when there is one, and it is the next now.
    bool go_on_from(const PlanPart& part);
    //  Nothing works at `part`. A part before it that the marker does not lead
    //  to may be missing: true when there is one, and it is the next now. Each
    //  comes back once, and a wild Pokemon twice: it may have been another
    //  species. Those that were skipped and the wild ones go first.
    bool go_back_from(const PlanPart& part);
    //  Nothing works at `part`, behind the same door as the wild Pokemon before
    //  it: that one may not be caught. Then it is the next again, at most twice,
    //  and once when go_on_from() gave it up before.
    const PlanPart* go_back_to_catch(const PlanPart& part);
    //  Nothing works at `part`, and that it is the one was a guess: true when the
    //  story may be at another one where the marker stood last, to be reached in
    //  another way. marker_at() gives that one from now on.
    bool try_another(const PlanPart& part);
    //  Ansha made the donut of `part`, or does not offer it, and still nothing
    //  works there. Its mission may be done already, when it is one of those that
    //  come in any order: true then, and the story is at the one after it now.
    bool mission_was_done(const PlanPart& part);
    //  The game says so. Not every mission of the plan ends like that.
    void mission_complete();
    //  The last mission of the plan completed.
    bool over() const{
        return m_over;
    }

    //  0 when it is not known.
    int mission_number() const{
        return m_mission;
    }
    //  There are some in StoryPlan::others_of(), and they are done.
    bool others_done() const;
    //  What the game calls the mission `number`.
    std::string name_of(int number) const{
        const PlanMission* const mission = m_plan.mission(number);
        return mission ? mission->name : std::string();
    }
    //  The part after `part` that a marker at this place leads to. Null when it
    //  leads to none or to one before it.
    const PlanPart* part_after_at(const PlanPart& part, const CityPoint& marker) const;
    //  The last part before `part` that the marker leads to; null when there is
    //  none.
    const PlanPart* marker_before(const PlanPart& part) const;
    //  The arena behind the door that `part`, a talk, leads through. Null when
    //  there is none, or when it takes a special donut.
    const PlanPart* arena_behind(const PlanPart& part) const;
    //  The special donuts that the story asks for after `part`.
    std::vector<std::string> donuts_to_come(const PlanPart& part) const;
    //  Null when it is not known, or not one of the plan.
    const PlanMission* mission() const{
        return m_plan.mission(m_mission);
    }

private:
    size_t index_of(const PlanPart& part) const{
        return (size_t)(&part - m_plan.parts().data());
    }
    //  Part number `other` is one of the same mission in the same place.
    bool same_place(const PlanPart& part, size_t other) const;
    //  This mission waits for others first, and the part before that was in the
    //  same place: the marker has not moved on yet.
    bool too_soon(size_t part) const;
    //  A mission that waits for others, and its first part is where an earlier
    //  mission was as well: not before the others are done.
    bool waits_for_others(size_t part) const;
    //  The mission that is likely to come after this one.
    std::optional<int> mission_after_this() const;
    //  `part` may be the next with a marker after part number `before`.
    bool may_follow(size_t part, size_t before) const;
    //  While the mission is not known: of the parts `here` those that may be.
    std::vector<size_t> that_fit(std::vector<size_t> here, const CityPoint& marker) const;
    std::optional<size_t> find(const CityPoint& marker, bool& sure) const;
    //  Of some portals the plan only knows the part of the city that they are
    //  in: the one that the marker may stand at, where nothing else is near.
    std::optional<size_t> portal_around(const CityPoint& marker) const;
    bool is_portal_around(size_t part, const CityPoint& marker) const;
    //  The same for the next part, when all before it in this mission is done and
    //  nobody was in there. Then the marker does not stand for a later mission,
    //  also when one has a part right there.
    std::optional<size_t> next_portal(const CityPoint& marker) const;

    //  The part of this mission that waits for other missions; not the first.
    std::optional<size_t> halfway() const;
    //  The first part of this mission that is not done, when that is known.
    std::optional<size_t> next_part() const;
    //  Where the story is in the plan's order: the first turn that may be next.
    size_t turn_now() const;
    //  The part that the missions of its `after` come before, when `mission` is
    //  one of them.
    std::optional<size_t> part_after(int mission) const;
    //  They are two of those that come in any order, or one and the mission that
    //  waits for them.
    bool together(int mission, int other) const;
    //  The story is at part number `part`.
    void go_to(size_t part);
    //  The story is only now at part number `part`: what was tried or passed
    //  after it still has to be done.
    void not_past(size_t part);
    void to_next_mission();
    //  To the first mission that the next part waits for. That is a guess: the
    //  marker tells which of them the game wants.
    void begin_what_comes_first();

    const StoryPlan& m_plan;
    //  The mission that the player filled in.
    const int m_told;
    int m_mission;
    bool m_guess = false;
    bool m_over = false;
    //  All of a mission was done and the game has not said that it is complete.
    bool m_unsaid = false;
    //  Per mission that has begun: its first part that is not done.
    std::map<int, size_t> m_next;
    std::set<int> m_complete;
    //  Something happened at it, and the marker has not told yet what that was.
    std::optional<size_t> m_happened;
    //  Done last: the marker may stand there for a moment longer.
    std::optional<size_t> m_last_done;
    //  Where the marker stood last.
    std::optional<CityPoint> m_marker;
    //  And since then there was none.
    bool m_marker_gone = false;
    //  While the mission is not known: the parts that the marker may have been
    //  at, and where that was.
    std::vector<size_t> m_maybe;
    std::optional<CityPoint> m_maybe_at;
    //  The mission follows from m_maybe and from no marker being there. The next
    //  marker may say otherwise.
    bool m_mission_guessed = false;
    //  Points to win that go_on_from() passed: when no marker shows, the story
    //  is at those after all.
    std::optional<size_t> m_points_passed;
    //  Per part of the plan.
    std::vector<bool> m_done;
    std::vector<bool> m_skipped;
    //  Done, but only because go_on_from() passed it.
    std::vector<bool> m_passed;
    //  How often go_back_from() went back to it.
    std::vector<size_t> m_returns;
};



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
