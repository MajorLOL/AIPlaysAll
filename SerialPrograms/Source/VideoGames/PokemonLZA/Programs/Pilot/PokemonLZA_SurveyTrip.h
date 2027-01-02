/*  PokemonLZA - On the way to the distortions
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  A survey of Mega Dimension wants points from Hyperspace, and its portals, the
 *  distortions, stand all over the city. The game's marker leads to none of
 *  them, but the map shows them. This has Ansha make donuts, which open the
 *  portals, looks on the map, and walks to one portal after the other.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_SurveyTrip_H
#define PokemonAutomation_PokemonLZA_SurveyTrip_H

#include <functional>
#include <optional>
#include <vector>
#include "CommonTools/ScreenMachine/ScreenObservation.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryTypes.h"
#include "PokemonLZA_LumioseMap.h"
#include "PokemonLZA_MissionWalk.h"
#include "PokemonLZA_StoryPlan.h"
#include "PokemonLZA_WayWalk.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


enum class AnshaEnd{
    MADE,
    TOO_FEW_BERRIES,
    NOT_OFFERED,    //  A special one that is not in the menu: it may be made already.
    FAILED,
};

struct AnshaVisit{
    AnshaEnd end = AnshaEnd::FAILED;
    //  It can be fewer than were asked for.
    int made = 0;
};

//  A portal in a yard or a building has its A prompt so many metres from its
//  place at most.
constexpr double PORTAL_REACH = 15;

//  A portal as the map shows it.
struct PortalPlace{
    CityPoint place;
    //  Trainers are behind it instead of wild Pokemon.
    bool battles = false;
};

//  What came of a visit to Hyperspace.
struct SurveyVisit{
    //  The bar of the survey when it was last read.
    std::optional<int> have;
    std::optional<int> need;
    //  All the points are there. The numbers may not have been read then.
    bool full = false;
    bool knocked_out = false;
};

enum class ArenaEnd{
    CAUGHT,
    LOST,       //  The battle, or the time was over.
    NOT_CAUGHT,
    NOBODY,     //  Nobody was there to battle with.
    //  Lost again and again. The game still asks whether to try again, with the
    //  same donut: it was a special one, which giving up would cost.
    STILL_ASKS,
};

//  Of Mega Dimension. All of them, or none for a story without portals.
struct PortalHooks{
    //  From anywhere in the city: has Ansha make donuts. The player stands in
    //  front of her hotel after it.
    std::function<AnshaVisit(const PlanDonuts& donuts)> make_donuts = nullptr;
    //  The distortions on the map that such donuts open. `player`: where the
    //  player is. None when the map did not open.
    std::function<std::optional<std::vector<PortalPlace>>(const CityPoint& player, const PlanDonuts& donuts)> find_distortions = nullptr;
    //  The player is in Hyperspace, and the time of the donut runs.
    std::function<bool(const ScreenObservation& look)> in_hyperspace = nullptr;
    //  Earns points there, up to the end of the donut or of the survey. `battles`
    //  as in PortalPlace.
    std::function<SurveyVisit(bool battles)> survey = nullptr;
    //  Beats and catches the Pokemon of an arena that such a donut opens.
    std::function<ArenaEnd(const PlanDonuts& donuts)> arena = nullptr;
};


class SurveyTrip{
public:
    //  They have to outlive this object. Without `city` it finds nothing.
    SurveyTrip(const PortalHooks& hooks, MissionWalk& walk, WayWalk& ways, const LumioseMap* city);

    //  Another survey.
    void start_over();

    //  A step on the way to the next portal. `view`: the minimap of `look`.
    //  TALKED: A was taken there. TIME_OVER: it waits for other distortions. Fails as MissionWalk::walk_to()
    //  when the game is not there or nobody knows where the player is, or as
    //  "no_donut" or "no_distortion".
    WalkOutcome go(
        PlzaBackend& backend, const ScreenObservation& look, const std::optional<MinimapView>& view, const PlanDonuts& donuts
    );

    //  The player is in Hyperspace. Returns whether the map showed that trainers
    //  are there.
    bool got_in();
    //  Distortions since the last visit that it did not get into. Not those that
    //  it went to when Ansha had made no donut: they tell nothing.
    size_t given_up() const{
        return m_given_up;
    }
    //  At the distortion of the last talk.
    size_t talks_here() const{
        return m_talks_here;
    }

private:
    //  To the next place to try; none left: false.
    bool choose(const CityPoint& player);
    bool was_tried(const CityPoint& place) const;
    void give_up_target();
    WalkOutcome wait_for_others(PlzaBackend& backend, const ScreenObservation& look, bool night);

    const PortalHooks& m_hooks;
    MissionWalk& m_walk;
    WayWalk& m_ways;
    const LumioseMap* const m_city;

    int m_donuts_left = 0;
    //  Ansha made none: only those in the bag are left, if any.
    bool m_no_more_donuts = false;
    bool m_too_few_berries = false;
    size_t m_donut_failures = 0;
    //  She made none, and no portal opened after it: so often in a row.
    size_t m_times_without = 0;
    //  Portals that did not open, in a row.
    size_t m_closed = 0;
    size_t m_given_up = 0;

    std::vector<PortalPlace> m_found;
    //  The map was read, and m_found is what it showed.
    bool m_looked = false;
    bool m_night_of_look = false;
    size_t m_looks_in_vain = 0;
    std::vector<CityPoint> m_tried;
    struct Target{
        CityPoint place;
        bool battles = false;
        size_t talks = 0;
        //  Over the roofs, once the streets did not lead there.
        std::vector<PlanWay> ways = {};
    };
    std::optional<Target> m_target;
    size_t m_talks_here = 0;
    size_t m_strolls = 0;

    struct Waiting{
        bool night;
        WallClock since;
    };
    std::optional<Waiting> m_waiting;
    size_t m_waits = 0;
};



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
