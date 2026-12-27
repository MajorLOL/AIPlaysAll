/*  VS Seeker Session
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the VS Seeker Trainer decides, without the console: what a battle
 *  brought, when to go back to the nurse and when to stop. It plays only
 *  through VsSeekerIO, so that a pretend game can play it too
 *  (PokemonFRLG_VsSeekerTrainer_Tests.cpp).
 *
 *  The game (pokefirered, src/vs_seeker.c): the VS SEEKER is ready again after
 *  100 steps. It reaches the trainers up to 7 tiles to the side and 5 up or
 *  down. A trainer who was beaten before wants another battle 70 times in 100,
 *  and only when the player talks to them.
 *
 *  The walks and the battles are the AutoStory's: its step REMATCH
 *  (story_rematch()), with the routes of its option "Earn money for the Elite
 *  Four", or with a line of tiles beside any trainer (VsSeekerLine).
 *
 *  Experimental: not tried on a Switch yet.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_VsSeekerSession_H
#define PokemonAutomation_PokemonFRLG_VsSeekerSession_H

#include <stdint.h>
#include <string>
#include <vector>
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerButtons.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryScript.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  When to stop: at the first of these. 0: not by this.
struct VsSeekerGoals{
    uint64_t battles = 0;
    uint64_t money = 0;         //  prize money of this run
    int level = 0;              //  of the first Pokemon of the party
    //  Battles before it goes back to the nurse.
    int battles_per_trip = 12;
};

enum class VsSeekerEnd{
    NONE,
    BATTLES,
    MONEY,
    LEVEL,
    BUTTON,
    NO_VS_SEEKER,
    LEVEL_NOT_READ,
    LOST,
    WORN_OUT,       //  without a nurse: low on HP or PP, or the first one fainted
    NO_BATTLES,
};
const char* vs_seeker_end_text(VsSeekerEnd end);


//  The prize money in a battle text ("red got $2088 for winning!", as the
//  AutoStory reads it: lower case). 0: none in it, or not read for sure.
//  "known": what the trainers here pay. Only that (or twice that, with the
//  AMULET COIN) is believed then. Empty: whatever a trainer can pay.
int vs_seeker_prize(const std::string& text, const std::vector<int>& known);

//  The level in "x grew to lv. 45!". -1: none.
int vs_seeker_level(const std::string& text);

//  Back to the nurse (or stop, without one) after a battle that left this much:
//  the HP bar (0 to 1, below 0: not seen), and few attacks left. The AutoStory's
//  own limit for its walks.
bool vs_seeker_worn_out(double hp, bool few_attacks);

//  story_rematch() gives up after three rounds without a battle: "the player is
//  not at the trainer's side". One trainer alone does not want to that often in
//  1 of 37 tries. So it may try again, twice.
bool vs_seeker_try_again(const std::string& error, int tries);


//  What the run brought so far.
class VsSeekerTally{
public:
    //  "least": what is counted for a battle whose prize money was not read (0:
    //  the last amount that was).
    VsSeekerTally(const VsSeekerGoals& goals, int least);

    //  A battle with a trainer is over: its last texts. Taken as won, unless
    //  they say that it was lost.
    void battle(const std::vector<std::string>& texts, const std::vector<int>& known);
    //  The team fainted: the battle that was counted last (with a trainer, or
    //  "wild") was not won.
    void lost(bool wild);
    //  The texts of any battle: did somebody reach the level that is wanted?
    void look_for_level(const std::vector<std::string>& texts);
    //  A level is one of the goals.
    bool level_wanted() const{ return m_goals.level > 0; }
    //  The level as the summary has it (-1: not read).
    void read_level(int level);

    //  The goal that is reached (NONE: go on).
    VsSeekerEnd goal() const;
    //  Enough on this trip: a goal is reached, or may be (the level: the summary
    //  tells).
    bool enough() const;
    //  Battles to win before the next look: "most", or fewer.
    int wanted(int most) const;

    uint64_t wins() const{ return m_wins; }
    uint64_t losses() const{ return m_losses; }
    uint64_t money() const{ return m_money; }
    //  Battles whose prize money was not read.
    uint64_t unread() const{ return m_unread; }
    int first_level() const{ return m_first_level; }
    int level() const{ return m_level; }

    //  "24 battles won, 48384 prize money, level 41 to 43"
    std::string summary() const;

private:
    const VsSeekerGoals m_goals;
    const int m_least;
    uint64_t m_wins = 0;
    uint64_t m_losses = 0;
    uint64_t m_money = 0;
    uint64_t m_unread = 0;
    int m_first_level = -1;
    int m_level = -1;
    bool m_level_seen = false;
    int m_last_read = 0;
    //  The battle that was counted last.
    bool m_last_won = false;
    bool m_last_unread = false;
    int m_last_money = 0;
};


enum class VsSeekerVisit{
    DONE,           //  the battles that were asked for are won, or enough for this trip
    WORN_OUT,
    NO_BATTLES,     //  time is up, or many rounds in a row without a battle
    NO_VS_SEEKER,
};

//  The team fainted, and the player is in front of a nurse.
struct VsSeekerLost{
    bool wild = false;      //  in a wild battle
};

//  What the session does in the game. Anything unexpected: an
//  OperationFailedException, which ends the session where the player stands.
//  Each of them may throw VsSeekerLost.
class VsSeekerIO{
public:
    virtual ~VsSeekerIO() = default;

    //  At the start: is the player where the program starts? With a nurse the
    //  team is healed.
    virtual void begin() = 0;
    virtual bool has_vs_seeker() = 0;
    //  The first Pokemon of the party. -1: not read.
    virtual int read_level() = 0;
    //  From the nurse to the trainers. (Nothing without a nurse.)
    virtual void go_to_trainers() = 0;
    //  Until "wanted" battles are won, or enough; each goes to the tally.
    virtual VsSeekerVisit battles(int wanted) = 0;
    //  Back to the nurse, and heal. (Nothing without a nurse.)
    virtual void go_to_nurse() = 0;
    //  The numbers are up to date.
    virtual void trip_done() = 0;
    virtual bool stop_wanted() = 0;
};

//  "nurse": with trips to the trainers and back. Else the player stays beside
//  the trainer, and it stops when the team is worn out.
VsSeekerEnd run_vs_seeker_session(
    VsSeekerIO& io, VsSeekerTally& tally, const VsSeekerGoals& goals, bool nurse
);

//  Without a nurse: battles between two looks at where the player stands.
constexpr int VS_SEEKER_BATTLES_HERE = 5;


//  One round of the AutoStory to the two trainers on Route 13: from the nurse of
//  Fuchsia City to them, the battles, back, the nurse. False: the story data has
//  no such round.
struct VsSeekerRound{
    std::vector<const StoryStep*> there;
    const StoryStep* rematch = nullptr;
    std::vector<const StoryStep*> back;
    const StoryStep* heal = nullptr;
};
bool vs_seeker_route13(const StoryScript& script, VsSeekerRound& round);

//  Sheila (level 29; level 49 once the Elite Four is beaten) and Lola (level 27):
//  Beauties, who pay 72 for each level of their last Pokemon.
inline const std::vector<int>& vs_seeker_route13_prizes(){
    static const std::vector<int> PRIZES{1944, 2088, 3528};
    return PRIZES;
}


//  The step REMATCH for any trainer: the player stands beside them, facing
//  "trainer". From that tile a line of "length" tiles (that one is the first)
//  goes to "line", all free to walk on: up and down along it until the VS SEEKER
//  is ready again.
class VsSeekerLine{
public:
    VsSeekerLine(DpadPosition trainer, DpadPosition line, int length);
    VsSeekerLine(const VsSeekerLine&) = delete;
    void operator=(const VsSeekerLine&) = delete;

    const StoryScript& script() const{ return m_script; }
    const StoryStep& rematch() const{ return m_step; }
    //  Steps of one walk.
    int steps() const;

    //  The line cannot go into the trainer.
    static bool possible(DpadPosition trainer, DpadPosition line);

private:
    std::vector<StoryRun> m_runs;
    std::vector<StoryLeg> m_legs;
    std::vector<int32_t> m_lists;
    StoryStep m_step;
    StoryScript m_script;
};


}
}
}
#endif
