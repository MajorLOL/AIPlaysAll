/*  Story Training
 *
 *  AIPlaysAll's own.
 *
 *  Raises the first Pokemon of the party to a level, between two checkpoints of the Auto Story:
 *  it battles with Let's Go around a Pokemon Center, and heals and saves there. The loop is the
 *  one of the Material Farmer, without its sandwiches.
 *
 *  Experimental. On a Switch it trained from level 10 to 13 at the first place on 29 December 2026,
 *  but slowly: 27 knock-outs in 81 minutes. Half of the rounds walked into the desk of the Pokemon
 *  Center, and the others waited more than they walked. What came out of that is tried in a made-up
 *  game only.
 *
 */

#ifndef PokemonAutomation_PokemonSV_StoryTraining_H
#define PokemonAutomation_PokemonSV_StoryTraining_H

#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/Time.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Language.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"

namespace PokemonAutomation{
    class EventNotificationOption;
namespace NintendoSwitch{
namespace PokemonSV{

struct AutoStoryStats;


//  One stretch of a walk: `walk` without a stop, then `steps` times Let's Go with a step of `stride`.
struct StoryTrainingLeg{
    //  Where to turn to: the place of the N on the minimap, in radians clockwise. As in
    //  DirectionDetector::change_direction(), so that the numbers of the segments fit.
    double north;
    size_t steps;
    Milliseconds walk = Milliseconds(0);
    Milliseconds stride = Milliseconds(1600);
};

//  The walk of one round, from where the player lands at the Pokemon Center.
struct StoryTrainingWalk{
    std::vector<StoryTrainingLeg> legs;
    //  If given, first this, to where the walk starts.
    std::function<void(SingleSwitchProgramEnvironment& env, ProControllerContext& context)> go_to_start;
};

struct StoryTrainingPlace{
    std::string name;
    //  The story is at this Pokemon Center at the start of this checkpoint.
    size_t checkpoint;
    //  The levels of the first Pokemon for which this place is meant.
    int lowest_level;
    int highest_level;
    //  From outdoors to the Pokemon Center of this place: also used after each round. The one of
    //  all places here flies to the closest one, so the story has to be near it already.
    std::function<void(SingleSwitchProgramEnvironment& env, ProControllerContext& context)> go_there;
    //  The ways that the story knows here. See StoryTrainingWays for how one is chosen.
    std::vector<StoryTrainingWalk> walks;
    //  No doors around it, so any way from the Pokemon Center can be tried.
    bool open_country = false;
};

//  In the order of the checkpoints.
const std::vector<StoryTrainingPlace>& story_training_places();
//  The one where the story is at the start of this checkpoint. Null if there is none.
const StoryTrainingPlace* story_training_place(size_t checkpoint);


struct StoryTrainingSettings{
    //  Go back to heal below this part of the HP.
    double heal_below = 0.5;
    //  Heal after so many rounds in any case.
    size_t rounds_per_heal = 10;

    WallDuration read_level_every = std::chrono::minutes(4);
    WallDuration save_every = std::chrono::minutes(15);

    //  The training stops with an error after this.
    WallDuration no_level_limit = std::chrono::minutes(45);     //  Without a new level and without a win.
    WallDuration slow_level_limit = std::chrono::hours(6);      //  Without a new level, in any case.
    WallDuration time_limit = std::chrono::hours(12);           //  In all. Zero: no limit.
    size_t unread_limit = 5;        //  So often in a row the level could not be read.
    size_t reset_limit = 6;         //  Back to the last save, without a new level in between.

    //  Win the battles that start by themselves (with a wild Pokemon that ran into the player) with
    //  the first move. False: run away. A shiny is only heard, so without the sound of the game the
    //  program runs away too, unless `win_without_sound`.
    bool win_battles = true;
    bool win_without_sound = false;
    //  What to throw at a shiny in such a battle. Without a language, or if it is not caught, the
    //  program stops with the battle open.
    Language language = Language::None;
    std::string shiny_ball = "poke-ball";
    uint16_t shiny_ball_limit = 30;
    //  For the message about a shiny.
    EventNotificationOption* notif_status_update = nullptr;

    //  The levels at which the first Pokemon evolves. Near them the rounds are battles of its own.
    std::vector<int> evolves_at;
    //  After so many of those rounds without a level it goes on with Let's Go. Sooner after some
    //  in which it won nothing.
    size_t evolution_rounds = 40;
    size_t evolution_empty_rounds = 6;
    //  After so many wins in one round it goes back to heal.
    size_t evolution_battles_per_round = 4;

    //  How long a step waits at most for the first knock-out of the Pokemon that was sent out (see
    //  StoryTrainingPace), and how long for the next one.
    Milliseconds wait_per_step = Milliseconds(4000);
    Milliseconds wait_for_next_kill = Milliseconds(6000);
};


//  Which way to walk. Nobody knows where the wild Pokemon are around each Pokemon Center, so the
//  training finds out: it tries the ways of the place and some around them once, and goes on with
//  the one that gives the most wins for its time.
class StoryTrainingWays{
public:
    explicit StoryTrainingWays(const StoryTrainingPlace& place);

    //  Where north is on the minimap with the camera behind the player, after a flight or after
    //  healing. The desk of the Pokemon Center is right behind the player then, so the ways into it
    //  are taken out, and new ones are added. Only the first call does something.
    void landed(double north);
    bool has_landed() const{ return m_landed; }

    //  The way for the next round.
    size_t pick() const;
    const StoryTrainingWalk& walk(size_t way) const{ return m_ways[way].walk; }
    size_t size() const{ return m_ways.size(); }

    //  A round is over.
    void done(size_t way, uint64_t wins, WallDuration took);
    //  The round went wrong, and the game goes back to the last save.
    void failed(size_t way);

    //  For the log.
    std::string text(size_t way) const;

private:
    struct Way{
        StoryTrainingWalk walk;
        size_t rounds = 0;
        uint64_t wins = 0;
        double seconds = 0;
    };
    double score(const Way& way) const;
    bool has_way_near(double north) const;

    const bool m_open_country;
    bool m_landed = false;
    std::vector<Way> m_ways;
};


//  How long a step waits before it walks on, if nothing was knocked out yet. Around a weak place it
//  takes a second, against stronger Pokemon more: it follows the knock-outs that it sees.
class StoryTrainingPace{
public:
    explicit StoryTrainingPace(Milliseconds longest) : m_longest(longest) {}

    //  After the 1.76 seconds in which the Pokemon is sent out.
    Milliseconds wait() const;
    //  The first knock-out of a step, so long after the button was pressed.
    void first_knockout(Milliseconds after);

private:
    const Milliseconds m_longest;
    Milliseconds m_expected = Milliseconds(2500);
};


//  Let's Go gives experience and levels, but a Pokemon does not evolve by it. That takes a level in
//  a battle of its own (or from a candy), at the level of the evolution or later.
class StoryEvolution{
public:
    StoryEvolution(std::vector<int> levels, size_t max_rounds, size_t max_empty_rounds);

    //  `by_battles`: since the last reading there was no Let's Go. Returns true if it must have
    //  evolved with this level.
    bool read(int level, bool by_battles);
    //  Whether the next level can make it evolve, so that the next round has to be battles.
    bool due() const;
    //  A round of battles is over. Returns true if that was the last try.
    bool round_done(size_t wins);
    //  It lost a battle: that counts for two rounds without a win.
    bool lost(){ return round_done(0) || round_done(0); }

private:
    std::vector<int> m_levels;      //  Still to come, in order.
    const size_t m_max_rounds;
    const size_t m_max_empty_rounds;
    int m_level = 0;
    size_t m_rounds = 0;
    size_t m_empty_rounds = 0;
};


//  Follows the level and the clock.
class StoryTrainingWatch{
public:
    StoryTrainingWatch(int goal, const StoryTrainingSettings& settings, WallClock now);

    //  The last level that was read. 0: none yet.
    int level() const{ return m_level; }
    bool reached() const{ return m_level >= m_goal; }
    bool time_to_read(WallClock now) const;
    //  If this reading needs a second one that says the same: the first one, the goal, or a jump.
    bool is_doubtful(int level) const;

    //  Returns true if it is a new level.
    bool read(int level, WallClock now);
    void not_read();
    //  The game went back to the last save.
    void went_back();
    //  How many knock-outs and battles were won so far. While there are new ones, a level can take
    //  longer: one of the last ones takes 70 to 150 knock-outs.
    void won(uint64_t total, WallClock now);

    //  Why the training has to stop. Empty: go on.
    std::string stop_reason(WallClock now) const;

    //  For the log, after read() returned true.
    std::string level_text(uint64_t knockouts) const;

private:
    const int m_goal;
    const StoryTrainingSettings m_settings;
    const WallClock m_start;
    int m_first = 0;
    int m_level = 0;
    int m_best = 0;
    WallClock m_last_read;
    WallClock m_last_gain;
    WallClock m_last_win;
    uint64_t m_wins = 0;
    WallDuration m_took;
    size_t m_not_read = 0;
    size_t m_went_back = 0;
};


//  Trains until `read_level` gives this level. It starts outdoors, near the Pokemon Center of
//  `place`, and ends where the player lands there, healed and saved: a checkpoint can start there.
//  If the level was reached already, it does nothing.
//
//  `read_level` is called in the overworld and has to end there. It gives nothing if the level
//  could not be read.
//
//  Throws a FatalProgramException if the training has to stop, see StoryTrainingSettings: another
//  try would not help. The last save is at the Pokemon Center then.
void train_lead_to_level(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    AutoStoryStats& stats,
    int level,
    const std::function<std::optional<int>()>& read_level,
    const StoryTrainingPlace& place,
    const StoryTrainingSettings& settings = StoryTrainingSettings()
);


void add_tests_StoryTraining(UnitTestDatabase& database);


}
}
}
#endif
