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
#include "Common/Cpp/Time.h"
#include "CommonTools/ScreenMachine/ScreenObservation.h"
#include "Pokemon/AutoStory/Engine/Pokemon_ScreenTimers.h"
#include "Pokemon/AutoStory/Pokemon_StoryFailure.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryTypes.h"
#include "PokemonLZA_MenuMemory.h"
#include "PokemonLZA_MissionWalk.h"
#include "PokemonLZA_RoomWalk.h"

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
};


class StoryPilot{
public:
    explicit StoryPilot(PilotHooks hooks);

    //  Called after everything that changes the progress.
    void on_progress(std::function<void(const PilotProgress& progress)> callback){
        m_on_progress = std::move(callback);
    }

    //  Plays until it cannot go on, and returns why.
    Pokemon::StoryFailure play(PlzaBackend& backend);

    const PilotProgress& progress() const{
        return m_progress;
    }

private:
    enum class Screen{
        HOME,
        BATTLE,
        FADE,
        MENU,
        CARD,
        TEXT,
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
    //  The failure when there were too many in this mission.
    std::optional<Pokemon::StoryFailure> count_loss();
    std::optional<Pokemon::StoryFailure> walk_on(PlzaBackend& backend, const ScreenObservation& look);
    std::optional<Pokemon::StoryFailure> look_for_mission(PlzaBackend& backend, const ScreenObservation& look);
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
    std::function<void(const PilotProgress& progress)> m_on_progress;
    PilotProgress m_progress;

    MissionWalk m_walk;
    RoomWalk m_room;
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
    //  The last battle was lost or left the team unable to fight.
    bool m_needs_healing = false;
    //  At the nurse: her menu is answered once, then closed.
    size_t m_nurse_answers = 0;
    bool m_at_nurse = false;
    std::optional<WallClock> m_last_heal;
    //  Flights to heal without a nurse, in a row.
    size_t m_heals_in_vain = 0;
    size_t m_recoveries = 0;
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
