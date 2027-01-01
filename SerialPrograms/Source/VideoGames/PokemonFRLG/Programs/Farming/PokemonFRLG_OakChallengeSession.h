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
 *  Two parts so far: before Brock, and before Misty. Another part is one more
 *  entry of oak_challenge_parts(), with its walks in Tools/FRLGStoryGen
 *  (Spec_OakChallenge.cpp). A part goes from nurse to nurse (its stages): each
 *  has its places around her, and a way to the next one.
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


enum class OakVersion{
    FIRERED,
    LEAFGREEN,
    BOTH,                   //  (Only of a line: it is in both games.)
};
const char* oak_version_name(OakVersion version);

//  How the experience of a species grows (experience_tables.h).
enum class OakGrowth{
    MEDIUM_FAST,
    MEDIUM_SLOW,
    FAST,
    SLOW,
};

struct OakForm{
    const char* slug;
    const char* name;
    int level;              //  the form before evolves into it at this level (the first form: 0)
    bool stone = false;     //  with a MOON STONE, at any level (level: 0)
};

struct OakLine{
    int starter;            //  -1: a wild one. 0 Bulbasaur, 1 Squirtle, 2 Charmander
    OakGrowth growth;
    std::vector<OakForm> forms;
    //  From this level on it fights alone. Below it, the starter comes in and
    //  fights, and the two share the experience.
    int alone_from;
    //  The level it has when its training starts (the wild ones: on average).
    int first_level;
    //  Its later forms live in the grass too: having one does not tell that the
    //  first form was ever caught.
    bool later_forms_wild;
    OakVersion version = OakVersion::BOTH;
};

enum class OakSource{
    GRASS,
    GIFT,                   //  handed over for a talk (and the money for it)
    TRADE,                  //  one of the game's own trades
};

struct OakPlace{
    const char* segment;    //  of the part's script
    const char* name;
    //  First forms that are had there. In the grass also one that is only there
    //  for a trade.
    std::vector<std::string> species;
    int lowest_level;       //  of the wild Pokemon there
    OakSource source = OakSource::GRASS;
    const char* give = "";  //  TRADE: the species that goes
};

//  A nurse, what there is to do around her, and the way on. Its segments: those
//  of the script. "": it has none.
struct OakStage{
    const char* slug;       //  for the settings
    const char* town;
    //  Where the challenge is, for the page and the log.
    const char* where;
    //  In the order they are visited.
    std::vector<OakPlace> places;
    const char* door_segment;
    const char* balls_segment;
    const char* pc_segment;
    const char* training_segment;
    //  A trip for money, before the balls are bought.
    const char* money_segment;
    //  What the Mart gets before the balls are bought.
    std::vector<std::string> sells;
    int balls_each;         //  Poke Balls to buy for each catch (and one more)
    //  To the nurse of the next stage. The last one of a part: to its gym
    //  leader, and to the nurse of that town.
    const char* way_segment;
    const char* way;        //  "To ..."
};

struct OakPart{
    const char* title;
    const StoryScript& (*script)();
    std::vector<OakLine> lines;
    std::vector<OakStage> stages;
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
constexpr int OAK_GIFT_PRICE = 500;      //  MAGIKARP


//  The species that this starter's game has to register.
std::vector<std::string> oak_species(const OakPart& part, int starter, OakVersion version = OakVersion::FIRERED);
//  Where a species is in the part. False: not one of it.
bool oak_find(const OakPart& part, const std::string& slug, size_t& line, size_t& form);
const char* oak_name(const OakPart& part, const std::string& slug);

//  The experience a Pokemon of this level has.
int64_t oak_exp(OakGrowth growth, int level);
//  Battles from one level to another.
int oak_battles(const OakPart& part, const OakLine& line, int from, int to);
//  Battles for one form, from the form before it (the first form, and one that
//  comes with a stone: 0).
int oak_battles_for(const OakPart& part, const OakLine& line, size_t form);
//  Battles for everything that is new in the part, for the page.
int oak_battles_total(const OakPart& part, int starter, OakVersion version = OakVersion::FIRERED);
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

//  Before the first catch: everything is to do, but what there is no MOON STONE
//  for. There are two before Misty, and four species that want one.
OakStatus oak_first_status(const std::string& slug);

//  The gym leader after the species.
enum class OakGym{
    OFF,                //  left to the player
    TO_DO,
    BEATEN,
    NO_BATTLE,          //  there was none: beaten before
};

struct OakState{
    int starter = -1;
    OakVersion version = OakVersion::FIRERED;
    //  Where the challenge is: of oak_challenge_parts(), and of its stages.
    size_t part = 0;
    size_t stage = 0;
    //  The last part to play, and its gym leader. (Those before it are beaten on
    //  the way.)
    size_t until = 0;
    OakGym gym = OakGym::OFF;
    OakTable table;
    std::vector<OakMember> party;       //  slot 1 first
    std::vector<OakMember> boxes;
    bool boxes_known = false;
    //  The bag is known to have no ball.
    bool no_balls = false;
    //  The Mart can still help: the option is on, and the money was not short.
    bool can_buy = true;
    //  The bag is known to have no MOON STONE.
    bool no_stone = false;
    //  In this run, at this stage.
    bool bought = false;
    bool earned = false;                //  the trip for money
};

//  The gym leader of the part that is played is still to be beaten.
bool oak_gym_wanted(const OakState& state);
std::vector<std::string> oak_missing(const OakPart& part, const OakState& state);
//  Of the parts before the one that the state is in.
std::vector<std::string> oak_missing_before(const OakState& state);
//  What the table has and the party and the boxes (when they are known) do not
//  bear out: a species of which there is neither the Pokemon nor a later form of
//  it. Nothing is released here, so such a table is that of another game. (Not
//  the rows that the player skips.)
std::vector<std::string> oak_unproven(const OakPart& part, const OakState& state);
//  How many of a species the trades of the part still take.
int oak_to_trade(const OakPart& part, const OakState& state, const std::string& slug);
//  Battles still to do, as far as the party and the boxes tell.
int oak_battles_left(const OakPart& part, const OakState& state);
//  "9 species left, about 3100 battles (34 h)"
std::string oak_left_text(const OakPart& part, const OakState& state);


//  ---- What to do next

enum class OakDo{
    SWAP,           //  the starter ("slot") to the front
    EARN,           //  the trip for money
    BUY,            //  "count" POKe BALLs, and "keep" of the money is left
    CATCH,          //  "species" at "place"
    GIFT,           //  the one that is handed over at "place"
    TRADE,          //  party slot "slot" for the one of "place"
    TRAIN,          //  party slot "slot" to "level"
    STONE,          //  party slot "slot" gets a MOON STONE
    LOOK_IN_PC,     //  what is in the boxes?
    TAKE_OUT,       //  "slug" out of a box, party slot "slot" goes there
    WAY,            //  to the next stage
    GYM,            //  everything is registered: to the gym leader
    DONE,
    STUCK,          //  "why"
};
struct OakNext{
    OakDo what = OakDo::STUCK;
    int slot = 0;
    int level = 0;
    int count = 0;
    int keep = 0;
    size_t place = 0;
    size_t line = 0;
    std::string slug;
    std::vector<std::string> species;
    std::vector<std::string> more;      //  Of these one is caught that the player had before.
    std::string why;
};
//  The starter must be known, and in the party. "part": the one that the state
//  is in.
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

//  All of these start and end in front of the nurse, facing her (a way: in front
//  of the one of the next town). "stage": where the challenge is.
class OakChallengeIO{
public:
    virtual ~OakChallengeIO() = default;

    //  Is the player there?
    virtual void begin() = 0;
    //  Which nurse is it? Out of her door and in again, and a heal. The town of
    //  a stage. "": none of them.
    virtual std::string town() = 0;
    virtual std::vector<OakMember> read_party() = 0;
    virtual OakMember read_slot(int slot) = 0;
    virtual void swap(int a, int b) = 0;
    //  Sells what the stage sells. Then the balls: so many, and "keep" of the
    //  money is left.
    virtual OakPurchase buy_balls(const OakStage& stage, int count, int keep) = 0;
    //  "more": of these one is caught although the game shows that the player
    //  had one.
    virtual OakTrip catch_at(
        const OakPlace& place, const std::vector<std::string>& species, const std::vector<std::string>& more,
        const OakMember& starter
    ) = 0;
    virtual OakTrip train(const OakStage& stage, const OakTraining& training) = 0;
    virtual std::vector<OakMember> look_in_pc(const OakStage& stage) = 0;
    //  The party has six: its last one goes into the box.
    virtual void take_out(const OakStage& stage, const std::string& slug) = 0;
    //  A trip with nothing to decide: the one for money, and the one for a gift.
    virtual void trip(const std::string& segment, const OakMember& starter) = 0;
    //  The last one of six goes, "get" comes in its place.
    virtual void trade(
        const OakPlace& place, const std::string& give, const std::string& get, const OakMember& starter
    ) = 0;
    //  A MOON STONE for this slot. False: there is none in the bag.
    virtual bool use_stone(int slot) = 0;
    //  To the next nurse.
    virtual void way(const OakStage& stage, const OakMember& starter) = 0;
    //  To the gym leader, with a save right after the badge if "save". False:
    //  there was no battle.
    virtual bool beat_leader(const OakPart& part, const OakMember& starter, bool save) = 0;

    //  Save the game, then keep the table and the place.
    virtual void save(const OakState& state) = 0;
    //  Keep them only.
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
    OakSession(OakChallengeIO& io, OakState& state, const OakRules& rules);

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
    static constexpr int MOST_BALLS = 60;           //  bought in a run, at a stage
    static constexpr int MOST_EMPTY_PURCHASES = 2;  //  in a row
    static constexpr int MOST_EMPTY_GIFTS = 2;      //  in a row

private:
    const OakPart& part() const;
    const OakStage& stage() const;
    bool step(OakEnd& end);
    bool find_stage();
    void to_stage(size_t part, size_t stage);
    void read_party();
    void check_table();
    void look_in_pc();
    void take(const OakTrip& trip);
    void own(const std::string& slug, bool gained);
    void commit(bool always);
    int bring_to_last(int slot, const std::string& who);
    bool train(const OakNext& next);
    bool gym(OakEnd& end);

    OakChallengeIO& m_io;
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
    int m_empty_gifts = 0;
    std::string m_gift;                 //  the one that is handed over now
    const bool m_may_buy;
    //  For a training that brings nothing.
    std::string m_trained;
    int m_trained_level = -1;
    uint64_t m_trained_since = 0;
    int m_idle_trips = 0;
    int m_mix_ups = 0;
};

std::string oak_end_text(OakEnd end);
//  For the log and the message at the end: what is registered, what is left (of
//  the parts up to the one that the state is in).
std::string oak_summary(const OakState& state, OakEnd end, const std::string& why);


}
}
}
#endif
