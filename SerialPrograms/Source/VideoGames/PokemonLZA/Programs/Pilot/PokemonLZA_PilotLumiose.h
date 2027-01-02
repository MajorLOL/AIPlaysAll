/*  PokemonLZA - Lumiose City, for testing the pilot
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The streets and roofs of the real city with the story's plan in it: the
 *  pilot has to get from each part to the next, up the ladders and all.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_PilotLumiose_H
#define PokemonAutomation_PokemonLZA_PilotLumiose_H

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <vector>
#include "Pokemon/AutoStory/Testing/Pokemon_StoryFakeBackend.h"
#include "VideoGames/PokemonLZA/Inference/Map/PokemonLZA_MinimapReader.h"
#include "PokemonLZA_LumioseMap.h"
#include "PokemonLZA_PilotCity.h"
#include "PokemonLZA_StoryPilot.h"
#include "PokemonLZA_StoryPlan.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


struct PilotLumioseOptions{
    uint32_t seed = 1;
    //  The parts of the plan to play, from the first up to the one after the last.
    size_t begin = 0;
    size_t end = 1;
    //  Missions that may be done in any order come in another one than the plan's.
    bool shuffled = false;
    //  False: no Pokemon that walks around lets itself be caught. The story goes
    //  on without them.
    bool catches = true;
    //  Mega Dimension: the bag has berries for so many donuts.
    size_t berries = 1000;
    //  False: nor does one of the story. It is beaten, and the balls do nothing.
    bool balls = true;
    //  So many battles with a Pokemon of the story to catch are lost first.
    size_t losses = 0;
    //  So often a wild one behind a door looks caught and is not.
    size_t false_catches = 0;
    //  So often an arena looks won and is not.
    size_t false_arenas = 0;
    //  Ansha makes the special donuts also when the story does not ask for them.
    bool any_donut = false;
    //  Before all others the bag has so many donuts that open no portal.
    size_t other_donuts = 0;
    //  Hoopa's list closes after one that is not good enough.
    bool list_closes = false;
    //  The first visit that leaves a survey unfinished seems to have filled it,
    //  and its goal reads without the last digit.
    bool goal_misread = false;
    //  The arenas in the streets are up to so many metres from where the plan has them.
    double arenas_off = 0;
    //  One visit to Hyperspace brings up to so many percent of a survey.
    int survey_percent = 40;
    //  Once all parts are done the city stays as it is, without a marker.
    //  Otherwise the game goes back to the HOME menu.
    bool goes_on_after = false;
    //  The mission that ends without a card.
    int without_card = 0;
    //  None: some 80 metres on foot from where the first part begins.
    std::optional<CityPoint> start = std::nullopt;
    //  Wild Pokemon that attack, per run of the player.
    double wild = 0;
    //  The game shows its marker up to this many metres beside the place of the plan.
    double marker_off = 4;
    //  Every ladder is that of a scaffold: it ends on a narrow platform, with a
    //  second ladder two metres along the wall.
    bool scaffolds = false;
    //  The camera's direction on the minimap reads in this part of the looks.
    double camera_reads = 0.95;
    //  Then the game goes back to the HOME menu.
    Milliseconds limit = std::chrono::minutes(60);
};


class PilotLumioseGame : public Pokemon::FakeStoryBackend{
public:
    //  `city` and `plan` have to outlive this object.
    PilotLumioseGame(const LumioseMap& city, const StoryPlan& plan, const PilotLumioseOptions& options, CancellableScope& scope);

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override;
    virtual void stick(double degrees, Milliseconds duration, Milliseconds release, Pokemon::StoryPace pace) override;
    virtual void wait(Milliseconds duration) override;
    virtual ScreenObservation observe() override;

    std::optional<MinimapView> minimap();
    bool attack();
    void strike();
    void glide(double degrees, Milliseconds duration);
    CatchEnd catch_pokemon(bool wild);
    bool fly_to_center();
    bool fly_to_battle_zone();

    //  Of Mega Dimension.
    AnshaVisit make_donuts(const PlanDonuts& donuts);
    //  So many of the special ones were made.
    size_t specials_made() const{
        return m_specials_made;
    }
    std::vector<PortalPlace> find_distortions();
    bool in_hyperspace() const{
        return m_hyperspace && m_scenes.empty();
    }
    SurveyVisit survey();
    ArenaEnd arena();

    //  The part that is next; `options.end` when all are done.
    size_t part() const{
        return m_turn < m_order.size() ? m_order[m_turn] : m_options.end;
    }
    size_t falls() const{
        return m_falls;
    }
    Milliseconds time() const{
        return m_time;
    }
    const CityPoint& player() const{
        return m_player;
    }
    bool on_roof() const{
        return m_on_roof;
    }

private:
    struct Line{
        CityPoint from;
        CityPoint to;
    };
    struct Ladder{
        CityPoint foot;
        double degrees;
        bool from_platform = false;
    };
    struct Climb{
        Ladder ladder;
        double seconds = 0;
    };

    //  All parts are done.
    bool nothing_left() const{
        return m_turn >= m_order.size();
    }
    //  The game is at the HOME menu.
    bool over() const;
    //  What the plan says about the part that is next, for the ground here.
    void read_part();
    void part_done();
    //  Null: the minimap shows no mission.
    const PlanPart* part_of_marker();
    CityPoint start_place();
    void shuffle_missions();
    const PlanPart& part_now() const{
        return m_plan.parts()[m_order[m_turn]];
    }

    MinimapGround ground(const CityPoint& place) const;
    bool roof(const CityPoint& place) const;
    bool solid(const CityPoint& place) const;
    void move(double degrees, double metres, bool in_the_air);
    void fall();
    void to_street();
    const Ladder* ladder_here() const;
    const CityPoint* lift_here() const;
    bool at_part() const;
    void time_passes(Milliseconds duration);

    struct Distortion{
        CityPoint place;
        bool on_roof;
    };
    bool night() const;
    //  Others come by day, by night, and after a visit to one.
    void new_distortions();
    //  A place in a street, up to `metres` from `place`.
    CityPoint street_near(const CityPoint& place, double metres);
    const Distortion* distortion_here() const;
    //  For the portal or the arena that is next.
    std::string donut_wanted() const;
    bool has_donut_for(const PlanPart& part) const;
    //  A part that is still to be played wants it.
    bool is_offered(const PlanDonuts& donuts) const;
    void into_portal();
    void out_of_portal();

    const LumioseMap& m_city;
    const StoryPlan& m_plan;
    const PilotLumioseOptions m_options;
    PilotDice m_dice;

    CityPoint m_player;
    bool m_on_roof = false;
    std::optional<Climb> m_climb;
    //  On a platform: the next ladder.
    std::optional<Ladder> m_platform;
    double m_facing = 0;
    double m_camera = 0;
    Milliseconds m_time = Milliseconds(0);
    //  A Holovator takes the player up until then.
    std::optional<Milliseconds> m_lift_until;
    CityPoint m_lift;
    size_t m_falls = 0;
    size_t m_losses = 0;
    size_t m_false_catches = 0;
    size_t m_false_arenas = 0;

    //  The numbers of the parts to play, one after the other.
    std::vector<size_t> m_order;
    size_t m_turn = 0;
    //  None: the minimap shows no mission.
    std::optional<CityPoint> m_marker;
    bool m_part_on_roof = false;
    //  Where the part that is next really is.
    std::optional<CityPoint> m_place;
    //  Behind the door of a Pokemon to catch: no minimap there.
    bool m_inside = false;
    //  The battle that is on is with the Pokemon of the story to catch.
    bool m_with_legend = false;
    bool m_without_prompt = false;
    Milliseconds m_part_since{0};
    //  From how far its prompt shows.
    double m_reach = 0;
    std::vector<Line> m_roof_lines;
    std::vector<Line> m_street_lines;
    std::vector<Ladder> m_ladders;
    //  Those that begin on a roof: a wall is behind them there.
    std::vector<Ladder> m_roof_ladders;
    std::vector<CityPoint> m_lifts;
    std::vector<CityPoint> m_things;

    std::vector<Distortion> m_distortions;
    bool m_distortions_of_night = false;
    size_t m_berries;
    //  In the bag, by their recipes.
    std::vector<std::string> m_donuts;
    size_t m_specials_made = 0;
    bool m_goal_misread = false;
    //  Ansha made the donuts of the part, and says something at the hotel.
    bool m_donut_talk = false;
    bool m_hyperspace = false;
    int m_points = 0;

    std::deque<PilotScene> m_scenes;
    //  The battle that is on is the one with the wild Pokemon of the part.
    bool m_with_part = false;
    Milliseconds m_scene_start = Milliseconds(0);
    Milliseconds m_last_press = Milliseconds(0);
    int m_row = 0;
};



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
