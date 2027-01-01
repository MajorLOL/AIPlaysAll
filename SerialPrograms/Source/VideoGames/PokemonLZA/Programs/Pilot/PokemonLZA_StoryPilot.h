/*  PokemonLZA - Story pilot
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Plays the story on from wherever it is, without knowing the missions:
 *  walks to the mission marker, reads through the talks, takes the menus, and
 *  fights what stands in the way.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_StoryPilot_H
#define PokemonAutomation_PokemonLZA_StoryPilot_H

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string>
#include "Common/Cpp/Time.h"
#include "CommonTools/ScreenMachine/ScreenObservation.h"
#include "Pokemon/AutoStory/Engine/Pokemon_ScreenTimers.h"
#include "Pokemon/AutoStory/Pokemon_StoryFailure.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryTypes.h"
#include "PokemonLZA_MenuMemory.h"
#include "PokemonLZA_MissionWalk.h"
#include "PokemonLZA_RoomWalk.h"
#include "PokemonLZA_StoryGuide.h"
#include "PokemonLZA_SurveyTrip.h"
#include "PokemonLZA_WayWalk.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


//  What came of looking for the main mission on the map and in the mission list.
enum class Guidance{
    IS_ON,      //  The game guides to a mission already.
    TURNED_ON,
    NO_MISSION, //  There is nothing to turn on: the story is over, or waits.
    UNKNOWN,    //  The map did not open.
};

//  What came of a Pokemon to catch.
enum class CatchEnd{
    CAUGHT,     //  One of the story: the battle ended after a ball, which may have missed.
    MISSED,     //  Or it was knocked out.
    LOST,       //  The battle.
    NEVER_BEGAN,
    TOO_LONG,
};

//  What the pilot needs of the console, so that it also runs in a made-up game.
struct PilotHooks{
    MinimapLook minimap;
    //  The marker in the picture itself.
    MarkerLook marker;
    //  One attack on what can be locked on to. False: there is nothing.
    std::function<bool()> attack;
    //  What a menu's text looks like; optional.
    std::function<std::vector<bool>(const ScreenObservation& look)> menu_picture = nullptr;
    //  Turns the guidance of the main mission on when nothing is guided; optional.
    std::function<Guidance()> turn_on_guidance = nullptr;
    //  Flies to a Pokemon Center; false when it could not. Optional.
    //  `another`: to come from another side, so not always the same one.
    std::function<bool(bool another)> fly_to_center = nullptr;
    //  Flies to a Battle Zone of the Z-A Royale; false when it could not, as by
    //  day. Optional.
    std::function<bool()> fly_to_battle_zone = nullptr;
    //  The filled part of the first Pokemon's HP bar, if it reads; optional.
    std::function<std::optional<double>(const ScreenObservation& look)> lead_hp = nullptr;
    //  Beats and catches the Pokemon that the player stands in front of or is in
    //  a battle with, or a `wild` one that walks around there. Optional.
    std::function<CatchEnd(bool wild)> catch_pokemon = nullptr;
    //  Of the ways that are no streets.
    WayHooks ways = {};
    //  Of the donuts and the portals of Mega Dimension.
    PortalHooks portals = {};
};

//  What it knows of the game before it starts. Without, it only has the marker.
struct PilotStory{
    //  Both have to outlive the pilot.
    const LumioseMap* city = nullptr;
    const StoryPlan* plan = nullptr;
    //  The main mission that the player is at; 0 = the marker has to tell.
    int mission = 0;
    //  Nothing of that mission is done.
    bool just_begun = false;
    //  The caller loads the latest save after a failure. That takes two minutes:
    //  the pilot gives up sooner the first time, before the flights and nights of
    //  the Z-A Royale that take an hour.
    bool loads_save = false;
    //  The caller did, and no mission has completed since.
    bool loaded = false;
    //  StoryPlan::others_of() the mission are done.
    bool others_done = false;
};

//  What it has done so far.
struct PilotProgress{
    size_t missions = 0;    //  Main and side missions that completed.
    size_t goals = 0;       //  Places the marker pointed at.
    size_t talks = 0;
    size_t menus = 0;
    size_t battles = 0;
    size_t losses = 0;
    size_t heals = 0;
    size_t recoveries = 0;
    size_t royale_battles = 0;
    size_t visits = 0;      //  To Hyperspace.
    int main_mission = 0;   //  The one the story is at; 0 = not known.
    //  As in PilotStory.
    bool others_done = false;
};


class StoryPilot{
public:
    explicit StoryPilot(PilotHooks hooks, const PilotStory& story = {});

    //  Called after everything that changes the progress.
    void on_progress(std::function<void(const PilotProgress& progress)> callback){
        m_on_progress = std::move(callback);
    }

    //  Plays until it cannot go on, and returns why.
    Pokemon::StoryFailure play(PlzaBackend& backend);

    const PilotProgress& progress() const{
        return m_progress;
    }
    //  0 when it is not known.
    bool others_done() const{
        return m_guide && m_guide->others_done();
    }
    int main_mission() const{
        return m_guide ? m_guide->mission_number() : 0;
    }

private:
    enum class Screen{
        HOME,
        BATTLE,
        FADE,
        MENU,
        CARD,
        TEXT,
        HYPERSPACE,
        FREE,
        OTHER,
    };

    Screen classify(const ScreenObservation& look);
    std::optional<Pokemon::StoryFailure> step(PlzaBackend& backend, const ScreenObservation& look, Screen screen);
    std::optional<Pokemon::StoryFailure> check_time(const ScreenObservation& look);

    void read_on(PlzaBackend& backend, const ScreenObservation& look);
    std::optional<Pokemon::StoryFailure> answer(PlzaBackend& backend, const ScreenObservation& look);
    void close_card(PlzaBackend& backend, const ScreenObservation& look);
    std::optional<Pokemon::StoryFailure> fight(PlzaBackend& backend);
    std::optional<Pokemon::StoryFailure> catch_here(PlzaBackend& backend);
    //  Attacks a wild Pokemon near the player; false when there is none.
    bool begin_battle(PlzaBackend& backend);
    //  Nothing works at m_part: true when the plan has another part to try.
    bool try_another_part(PlzaBackend& backend, const Pokemon::StoryFailure& failure);
    //  The failure when there were too many in this mission.
    std::optional<Pokemon::StoryFailure> count_loss(PlzaBackend& backend);
    std::optional<Pokemon::StoryFailure> walk_on(PlzaBackend& backend, const ScreenObservation& look);
    std::optional<Pokemon::StoryFailure> look_for_mission(PlzaBackend& backend, const ScreenObservation& look);
    //  To a part of the plan, the way that the plan has for it.
    std::optional<Pokemon::StoryFailure> go_to_part(PlzaBackend& backend, const PlanPart& part);
    std::optional<Pokemon::StoryFailure> part_failed(PlzaBackend& backend, const PlanPart& part, Pokemon::StoryFailure failure);
    //  Of Mega Dimension: the donuts of a part, the way to an arena, a survey,
    //  and what there is to do behind a portal.
    AnshaEnd make_donuts(PlzaBackend& backend, const PlanPart& part);
    //  Those of `part`, and what the story needs after it.
    PlanDonuts donuts_of(const PlanPart& part) const;
    std::optional<Pokemon::StoryFailure> bring_donuts(PlzaBackend& backend, const PlanPart& part);
    //  Before the way to the portal. True when that took its time.
    bool prepare_for_arena(PlzaBackend& backend, const PlanPart& part);
    std::optional<Pokemon::StoryFailure> survey(PlzaBackend& backend, const ScreenObservation& look, const PlanPart& part);
    std::optional<Pokemon::StoryFailure> in_hyperspace(PlzaBackend& backend);
    std::optional<Pokemon::StoryFailure> in_arena(PlzaBackend& backend, const PlanPart& part);
    struct ArenaTries;
    ArenaTries& tries_at(const PlanPart& part);
    //  The marker shows that the story is past the survey `part` already.
    bool past_survey(const std::optional<MinimapView>& view, const PlanPart& part);
    //  On to the next part, when nothing shows that the story still wants this one.
    std::optional<Pokemon::StoryFailure> story_is_past(PlzaBackend& backend, const PlanPart& part);
    //  A part with a portal that leads to Hyperspace.
    static bool has_portal(const PlanPart& part){
        return part.kind == PlanPart::Kind::SURVEY || part.kind == PlanPart::Kind::ARENA;
    }

    //  Through a room that the minimap does not show.
    std::optional<Pokemon::StoryFailure> walk_inside(PlzaBackend& backend);
    //  The mission is on a building, and the plan has no way to it: up a ladder
    //  in the neighbourhood. No outcome when there is none left to try.
    std::optional<WalkOutcome> try_roofs(PlzaBackend& backend);
    bool look_for_roofs(PlzaBackend& backend);
    void now_at(PlzaBackend& backend, const PlanPart* part);
    //  The player stands somewhere else in the city than at `place`, and nothing
    //  is going on: after a lost battle that is a Pokemon Center.
    bool is_elsewhere(PlzaBackend& backend, const CityPoint& place);
    //  The program catches the Pokemon of m_part, if it is a part like that.
    bool to_catch() const;
    //  Something happened at m_part. One to catch is only done when it is caught.
    void part_happened();
    //  Where the plan has it, or for a portal where the marker stands.
    CityPoint place_of(const PlanPart& part) const;
    //  With what the player has to know to do it themselves.
    Pokemon::StoryFailure explained(Pokemon::StoryFailure failure) const;
    //  The player is at m_part, or was there last.
    bool near_part(double metres) const;
    //  The team is too weak for this mission: a while in a wild zone.
    void start_training(PlzaBackend& backend);
    std::optional<Pokemon::StoryFailure> train(PlzaBackend& backend, const ScreenObservation& look);
    //  Battles in the Z-A Royale for ticket points, a step at a time: the
    //  battles themselves come from play().
    std::optional<Pokemon::StoryFailure> royale(PlzaBackend& backend, const ScreenObservation& look);
    void start_royale(PlzaBackend& backend, bool until_marker, size_t most_nights);
    std::optional<Pokemon::StoryFailure> unknown_screen(PlzaBackend& backend, const ScreenObservation& look);
    //  Another try from another side; the failure itself when all were made.
    std::optional<Pokemon::StoryFailure> recover(PlzaBackend& backend, Pokemon::StoryFailure failure);
    void stroll(PlzaBackend& backend);
    //  Counts the place of the mission that the last walk saw, if it is a new one.
    void note_goal(PlzaBackend& backend);
    //  Flies to a Pokemon Center and has the team healed there.
    void heal(PlzaBackend& backend);
    void changed();

    PilotHooks m_hooks;
    const LumioseMap* m_city;
    std::optional<StoryGuide> m_guide;
    std::function<void(const PilotProgress& progress)> m_on_progress;
    PilotProgress m_progress;

    MissionWalk m_walk;
    WayWalk m_ways;
    RoomWalk m_room;
    SurveyTrip m_trip;
    MenuMemory m_menus;

    Pokemon::FlickerFilter m_battle;
    std::optional<Screen> m_screen;
    //  Since when the screen is this one.
    WallClock m_since;
    WallClock m_last_press;

    WallClock m_mission_since;
    WallClock m_goal_since;
    bool m_complete_shows = false;
    //  A battle was the last thing that happened, not followed by free control.
    bool m_after_battle = false;
    //  A talk or a film was: a battle now is the one of the story.
    bool m_after_talk = false;
    //  The last battle was lost or left the team unable to fight.
    bool m_needs_healing = false;
    //  At the nurse: her menu is answered once, then closed.
    size_t m_nurse_answers = 0;
    bool m_at_nurse = false;
    std::optional<WallClock> m_last_heal;
    //  Flights to heal without a nurse, in a row.
    size_t m_heals_in_vain = 0;
    size_t m_recoveries = 0;
    //  Of PilotStory: a load comes before all that takes long.
    bool m_loads_save;
    bool m_load_first;
    //  Since the last mission that completed.
    size_t m_losses_here = 0;
    bool m_loss_counted = false;
    size_t m_recoveries_here = 0;

    struct Goal{
        CityPoint place;
        size_t map_number;
    };
    //  The last place of the mission. It stays when the walk forgets its goal
    //  to try again: the same place is not a new goal then.
    std::optional<Goal> m_last_goal;
    //  A talk at the last goal, and no recovery since.
    bool m_talked_at_goal = false;
    //  Goals on a new map, in a row: whether they are other places is a guess.
    size_t m_unsure_goals = 0;
    size_t m_unknown_presses = 0;
    size_t m_guidance_tries = 0;
    size_t m_strolls = 0;

    struct Royale{
        //  Until the minimap shows the mission again; otherwise one night.
        bool until_marker;
        bool night = false;
        size_t battles_at_dusk = 0;
        size_t flights = 0;     //  Without a battle after them.
        size_t most_nights;
        size_t looks_with_mission = 0;  //  In a row.
        std::optional<WallClock> day_since = std::nullopt;
    };
    std::optional<Royale> m_royale;

    //  The part of the plan that the player goes to, or was at last.
    const PlanPart* m_part = nullptr;
    size_t m_part_tries = 0;
    size_t m_part_falls = 0;
    //  A battle or a talk stopped the player on the way that the plan has to it.
    bool m_on_way = false;
    //  Talks there that did not bring the story on.
    size_t m_part_talks = 0;
    //  Menus there since the last talk began.
    size_t m_part_menus = 0;
    //  A battle there was lost, and none won since.
    bool m_part_lost = false;
    //  The player attacked the wild Pokemon that is to be beaten there.
    bool m_beating = false;
    //  The Pokemon to catch that the last ball went to, and how many battles
    //  with it ended that way: the story goes on once it is really caught.
    const PlanPart* m_ball_at = nullptr;
    size_t m_balls_at_it = 0;
    //  A was taken at what may be a portal: what follows may be Hoopa's list of
    //  donuts, and that screen does not read. It gets so many A's more.
    size_t m_portal_presses = 0;
    //  Three donuts a talk, when the list stays open after one that is not good
    //  enough. Each takes an A, a yes, and one more.
    static constexpr size_t PRESSES_PER_DONUT = 3;
    static constexpr size_t PRESSES_AT_PORTAL = 3 * PRESSES_PER_DONUT;
    //  Talks that showed the list since a portal last opened: the next one
    //  begins so far down. New donuts may stand at the top again.
    size_t m_lists_in_vain = 0;
    //  A special donut that was made and is not used yet.
    std::string m_special_in_bag;
    //  Where the marker showed that the portal of m_part is.
    std::optional<CityPoint> m_portal_place;
    //  The game wanted so many points in the last visits, and not those of the
    //  survey that the plan is at.
    std::optional<int> m_other_survey;
    //  The part that the last donuts were made for.
    const PlanPart* m_donuts_for = nullptr;
    //  The donuts of this part are made, or Ansha does not offer them: when the
    //  marker still is at the hotel, it wants a talk.
    const PlanPart* m_talk_at_hotel = nullptr;
    size_t m_donut_failures = 0;
    //  Points of the survey, as last read, and visits since that brought none.
    std::optional<int> m_survey_points;
    size_t m_visits_here = 0;
    size_t m_visits_in_vain = 0;
    //  The bar of the survey was not full at the end of the last visit.
    bool m_survey_goes_on = false;
    //  Before any visit the marker stood at this later part, and the story came
    //  back from there.
    const PlanPart* m_past_survey_at = nullptr;
    struct ArenaTries{
        const PlanPart* part = nullptr;
        size_t lost = 0;
        size_t nobody = 0;      //  Of those: so often nobody was there.
        //  Battles that ended with a ball. The game can lead there again.
        size_t caught = 0;
        //  The last try to get a donut for it failed for want of berries.
        bool donut_missing = false;
    };
    //  At the arena that the player was at last.
    ArenaTries m_arena;
    //  The portal of the arena stayed closed, so often since the player was in.
    size_t m_arena_closed = 0;

    //  What it could not do and went on without, in this mission.
    std::string m_left_out;
    //  The game said that the last mission of the story is complete.
    bool m_all_complete = false;
    //  Without a marker, to the next place of the plan.
    bool m_without_marker = false;
    //  Nothing was at the place of the part before, without a marker: the story
    //  may be over. Until something shows that it is not.
    bool m_maybe_past = false;
    size_t m_walks_without_marker = 0;
    //  Since the last mission that completed.
    bool m_saw_marker = false;
    //  The guide went past a part that nothing was found of, and no marker since.
    bool m_passed_over = false;

    struct RoofSearch{
        CityPoint goal;
        std::vector<PlanWay> ways;
        size_t next = 0;
    };
    std::optional<RoofSearch> m_roofs;

    struct Training{
        const LumioseMap::WildZone* zone;
        size_t walks = 0;
        std::optional<WallClock> since = std::nullopt;
    };
    std::optional<Training> m_training;
    //  In this mission.
    size_t m_trainings = 0;
    //  Since the last new goal: the mission may show for a moment in between.
    size_t m_royale_nights = 0;
    size_t m_royale_nights_without_battle = 0;
    //  Nights in the Z-A Royale brought nothing since the last mission.
    bool m_royale_in_vain = false;
    std::optional<size_t> m_dusk_wait_logged;
};



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
