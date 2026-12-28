/*  Professor Oak Challenge Session
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The challenge: before each gym, register every Pokemon that can be had by
 *  then. This file is what the program knows and decides, without the console:
 *  which species a part of the challenge asks for, where they come from, how
 *  many battles they take, and what to do next. It plays only through
 *  OakChallengeIO, so that a pretend game can play it too
 *  (PokemonFRLG_OakChallenge_Tests.cpp).
 *
 *  One part so far: before Brock. Another part is one more entry of
 *  oak_challenge_parts(), with its walks in Tools/FRLGStoryGen
 *  (Spec_OakChallenge.cpp).
 *
 *  Experimental: not tried on a Switch yet.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_OakChallengeSession_H
#define PokemonAutomation_PokemonFRLG_OakChallengeSession_H

#include <stddef.h>
#include <stdint.h>
#include <map>
#include <string>
#include <vector>
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryScript.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  ---- What a part of the challenge asks for

enum class OakStatus{
    TODO,
    CAUGHT,
    EVOLVED,
    SKIP,                   //  Left out: only the player sets this.
};

struct OakForm{
    const char* slug;
    const char* name;
    int level;              //  the form before evolves into it at this level (the first form: 0)
};

struct OakLine{
    int starter;            //  -1: a wild one. 0 Bulbasaur, 1 Squirtle, 2 Charmander
    bool medium_slow;       //  how its experience grows (false: medium fast)
    std::vector<OakForm> forms;
    //  From this level on it fights alone. Below it, the starter comes in and
    //  fights, and the two share the experience.
    int alone_from;
    //  The level it has when its training starts (the wild ones: on average).
    int first_level;
    //  Its later forms live in the grass too: having one does not tell that the
    //  first form was ever caught.
    bool later_forms_wild;
};

struct OakPlace{
    const char* segment;    //  of the part's script
    const char* name;
    std::vector<std::string> species;   //  first forms that live there
    int lowest_level;       //  of the wild Pokemon there
};

struct OakPart{
    const char* title;
    const StoryScript& (*script)();
    std::vector<OakLine> lines;
    //  In the order they are visited.
    std::vector<OakPlace> places;
    //  The segments of the script for the rest.
    const char* balls_segment;
    const char* training_segment;
    const char* pc_segment;
    //  The gym leader after it, and the way there: it ends at the nurse of
    //  that town.
    const char* gym_segment;
    const char* gym_leader;
    const char* gym_town;
    //  Experience a won battle brings where it trains, on average: alone, and
    //  to each of two that share it.
    double exp_alone;
    double exp_shared;
};

const std::vector<OakPart>& oak_challenge_parts();

constexpr int OAK_STARTERS = 3;
const char* oak_starter_name(int starter);

//  Seconds a training battle takes, with the walks and the nurse (the
//  AutoStory's runs: docs/roadmap/07-world-records.md).
constexpr int OAK_SECONDS_PER_BATTLE = 39;
constexpr int OAK_BALL_PRICE = 200;


//  The species that this starter's game has to register.
std::vector<std::string> oak_species(const OakPart& part, int starter);
//  Where a species is in the part. False: not one of it.
bool oak_find(const OakPart& part, const std::string& slug, size_t& line, size_t& form);
const char* oak_name(const OakPart& part, const std::string& slug);

//  The experience a Pokemon of this level has.
int64_t oak_exp(bool medium_slow, int level);
//  Battles from one level to another.
int oak_battles(const OakPart& part, const OakLine& line, int from, int to);
//  Battles for one form, from the form before it (the first form: 0).
int oak_battles_for(const OakPart& part, const OakLine& line, size_t form);
//  Battles for everything, for the page.
int oak_battles_total(const OakPart& part, int starter);
//  Battles as a time: "1 h 5 min", "45 h".
std::string oak_duration(int battles);


//  ---- What the program knows

//  A Pokemon of the party or of a box. slug: "" when it was not read.
struct OakMember{
    std::string slug;
    int level = -1;
};

//  The progress: the page's table.
class OakTable{
public:
    OakStatus get(const std::string& slug) const;
    bool had(const std::string& slug) const{ return get(slug) != OakStatus::TODO; }
    //  True: it was something else.
    bool set(const std::string& slug, OakStatus status);
private:
    std::map<std::string, OakStatus> m_status;
};

//  The player has this Pokemon: what that proves goes into the table. Returns
//  the species that are new in it.
std::vector<std::string> oak_seen(const OakPart& part, OakTable& table, const std::string& slug);

//  The gym leader after the species.
enum class OakGym{
    OFF,                //  left to the player
    TO_DO,
    BEATEN,
    NO_BATTLE,          //  there was none: beaten before
};

struct OakState{
    int starter = -1;
    OakGym gym = OakGym::OFF;
    OakTable table;
    std::vector<OakMember> party;       //  slot 1 first
    std::vector<OakMember> boxes;
    bool boxes_known = false;
    //  The bag is known to have no ball.
    bool no_balls = false;
    //  The Mart can still help: the option is on, and the money was not short.
    bool can_buy = true;
    bool bought = false;                //  in this run
};

std::vector<std::string> oak_missing(const OakPart& part, const OakState& state);
//  What the table has and the party and the boxes (when they are known) do not
//  bear out: a species of which there is neither the Pokemon nor a later form of
//  it. Nothing is released here, so such a table is that of another game. (Not
//  the rows that the player skips.)
std::vector<std::string> oak_unproven(const OakPart& part, const OakState& state);
//  Battles still to do, as far as the party and the boxes tell.
int oak_battles_left(const OakPart& part, const OakState& state);
//  "9 species left, about 3100 battles (34 h)"
std::string oak_left_text(const OakPart& part, const OakState& state);


//  ---- What to do next

enum class OakDo{
    SWAP,           //  the starter ("slot") to the front
    BUY,            //  "count" POKe BALLs
    CATCH,          //  at "place"
    TRAIN,          //  party slot "slot" to "level"
    LOOK_IN_PC,     //  what is in the boxes?
    TAKE_OUT,       //  "slug" out of a box, party slot "slot" goes there
    GYM,            //  everything is registered: to the gym leader
    DONE,
    STUCK,          //  "why"
};
struct OakNext{
    OakDo what = OakDo::STUCK;
    int slot = 0;
    int level = 0;
    int count = 0;
    size_t place = 0;
    size_t line = 0;
    std::string slug;
    std::string why;
};
//  The starter must be known, and in the party.
OakNext oak_next(const OakPart& part, const OakState& state);

//  The starter's line of the party (the highest level counts). -1: none.
int oak_starter_in(const OakPart& part, const std::vector<OakMember>& party);

//  The first ball after one hit, or at once? One hit of the starter's weakest
//  move must leave the weakest wild Pokemon of the place some HP. (Not with a
//  critical hit, one in 16: that one may faint, and another one comes.)
//  "attack": as the summary says. Unknown (-1): at once.
bool oak_hit_is_safe(const OakPart& part, const OakPlace& place, const std::string& starter, int level, int attack);


//  ---- The session

//  What a visit to the grass brought.
struct OakTrip{
    std::vector<std::string> caught;
    //  Met, and the game shows that they were caught before.
    std::vector<std::string> owned;
    bool no_balls = false;
    bool shiny = false;     //  a shiny was caught
};

//  The whole party fainted: the player is at the nurse, healed. What the trip
//  brought before that.
struct OakLost{
    OakTrip trip;
};

struct OakPurchase{
    int bought = 0;         //  -1: not known, as many as the money allowed
    int64_t money = -1;     //  left over. -1: not read
};

//  A trip to the training place.
struct OakTraining{
    int slot;               //  of the party
    OakMember member;       //  who is there
    const OakLine* line;
    int level;              //  to this one, or back sooner after "most_battles"
    int most_battles;
    int heal_every;         //  battles until the nurse, when its HP last that long
    OakMember starter;      //  in slot 1
};
//  Battles before a heal: a weak one has one or two attacks, and needs two or
//  three of their 35 PP for each battle.
int oak_heal_every(const OakLine& line, int level);

//  All of these start and end in front of the nurse, facing her (the gym: in
//  front of the one of that town).
class OakChallengeIO{
public:
    virtual ~OakChallengeIO() = default;

    //  Is the player there? A heal.
    virtual void begin() = 0;
    virtual std::vector<OakMember> read_party() = 0;
    virtual OakMember read_slot(int slot) = 0;
    virtual void swap(int a, int b) = 0;
    virtual OakPurchase buy_balls(int count) = 0;
    virtual OakTrip catch_at(const OakPlace& place, const std::vector<std::string>& species, const OakMember& starter) = 0;
    virtual OakTrip train(const OakTraining& training) = 0;
    virtual std::vector<OakMember> look_in_pc() = 0;
    //  The party has six: its last one goes into the box.
    virtual void take_out(const std::string& slug) = 0;
    //  To the gym leader, with a save right after the badge if "save". False:
    //  there was no battle.
    virtual bool beat_leader(const OakMember& starter, bool save) = 0;

    //  Save the game, then keep the table.
    virtual void save(const OakState& state) = 0;
    //  Keep the table only.
    virtual void store(const OakState& state) = 0;

    //  Wild battles so far.
    virtual uint64_t battles() = 0;
    virtual void say(const std::string& text) = 0;
    //  The numbers changed.
    virtual void progress() = 0;
    virtual bool stop_wanted() = 0;
};

struct OakRules{
    bool save = true;
    int save_every = 50;        //  battles
    bool stop_at_shiny = true;
};

enum class OakEnd{
    DONE,
    BUTTON,
    SHINY,
    STUCK,
    LOSSES,
    NO_STARTER,
};

struct OakCounts{
    uint64_t caught = 0;
    uint64_t evolved = 0;
    uint64_t losses = 0;
};

class OakSession{
public:
    OakSession(OakChallengeIO& io, const OakPart& part, OakState& state, const OakRules& rules);

    //  Errors of the game come out as they are.
    OakEnd run();

    const OakCounts& counts() const{ return m_counts; }
    //  Why it is stuck.
    const std::string& why() const{ return m_why; }

    //  A training trip ends at the nurse after this many battles: the stop
    //  button, the save and the numbers wait no longer than that.
    static constexpr int BATTLES_PER_TRIP = 56;
    //  Losses with nothing gained in between: so many in a row, each within a
    //  few battles of the one before, or this many in all.
    static constexpr int MOST_QUICK_LOSSES = 5;
    static constexpr int QUICK_LOSS_BATTLES = 10;
    static constexpr int MOST_LOSSES = 20;
    static constexpr int MOST_EMPTY_TRIPS = 12;     //  to a place, in a row
    static constexpr int MOST_BALLS = 60;           //  bought in a run
    static constexpr int MOST_EMPTY_PURCHASES = 2;  //  in a row

private:
    bool step(OakEnd& end);
    void read_party();
    void check_table();
    void look_in_pc();
    void take(const OakTrip& trip);
    void own(const std::string& slug, bool gained);
    void commit(bool always);
    bool train(const OakNext& next);

    OakChallengeIO& m_io;
    const OakPart& m_part;
    OakState& m_state;
    const OakRules m_rules;

    OakCounts m_counts;
    std::string m_why;
    bool m_party_known = false;
    bool m_table_checked = false;
    bool m_changed = false;             //  the table, since it was kept
    bool m_shiny = false;
    uint64_t m_battles_saved = 0;
    int m_losses_in_row = 0;
    int m_quick_losses = 0;
    uint64_t m_battles_at_loss = 0;
    int m_empty_trips = 0;
    int m_balls_bought = 0;
    int m_empty_purchases = 0;
    //  For a training that brings nothing.
    std::string m_trained;
    int m_trained_level = -1;
    uint64_t m_trained_since = 0;
    int m_idle_trips = 0;
    int m_mix_ups = 0;
};

std::string oak_end_text(OakEnd end);
//  For the log and the message at the end: what is registered, what is left.
std::string oak_summary(const OakPart& part, const OakState& state, OakEnd end, const std::string& why);


}
}
}
#endif
