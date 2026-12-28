/*  AIPlaysAll Pokemon Showdown: what is known of the battle
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Reads the lines of a battle's room and keeps what they tell: of its own team
 *  everything (the server says it with every request), of the opponent only what was
 *  seen. worlds() fills in the rest with sets that Pokemon of that species have, as far
 *  as they agree with what was seen.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Showdown_Tracker_H
#define PokemonAutomation_AIPlaysAll_Showdown_Tracker_H

#include <memory>
#include <string>
#include <vector>
#include "Showdown_Battle.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Showdown{


//  A Pokemon as it was seen.
struct Seen{
    std::string name;           //  Its nickname
    uint16_t species = 0;       //  As it is in its team,
    uint16_t now = 0;           //  and what it became for good (a Mega Evolution).
    uint8_t level = 0;          //  0: not known.
    uint8_t gender = 0;
    bool met = false;           //  In the battle, not only in the preview of the teams.
    bool rests = false;         //  It went out: Regenerator may have healed it since.

    double part = 1;            //  Of its HP
    Status status = Status::NONE;
    uint8_t count = 0;          //  Toxic: how far it is. Sleep: the turns it slept.
    bool rested = false;

    std::vector<M> moves;       //  Those it has for sure.
    std::vector<uint8_t> uses;  //  The PP that each cost so far.
    A ability = A::NONE;        //  NONE: not known.
    bool item_known = false;
    I item = I::NONE;           //  Now, when known.
    I had = I::NONE;            //  At the start, when known.
    bool item_changed = false;  //  It does not have the one of the start any more.
    I used_item = I::NONE;
    std::vector<I> not_items;   //  What it did not have at the start.
    bool no_choice = false;     //  Not a Choice item either: it used two moves without going out.
    Type tera = Type::NONE;     //  NONE: not known.
    bool terastallized = false;
    bool gigantamax = false;
    bool ability_used = false;
    uint8_t times_hit = 0;

    //  Of its own team, from the request. (In those, uses is of moves too.)
    int hp = 0, max_hp = 0;     //  0: not known. Without the Dynamax.
    uint16_t stats[5] = {0, 0, 0, 0, 0};
    uint16_t stats_of = 0;      //  Which forme has those; 0: not known.

    bool alive() const{ return part > 0; }
};

//  Who is out. "active" has what the lines tell as they go; what they do not tell (how many
//  turns something still takes) is drawn anew for every world.
struct SeenActive{
    Active active;
    uint16_t forme = 0;             //  For as long as it is out; 0: its own.
    bool types_changed = false;
    A ability = A::NONE;            //  Another than its own; NONE: its own.
    int copy_slot = -1;             //  Transformed: into which one of the other team.
    M mimic = M::NONE;              //  What it learned in the place of Mimic.
    bool substitute_hit = false;
    bool confused = false;
    uint8_t confused_turns = 0;
    bool bound = false;
    uint8_t bound_turns = 0;
    uint8_t locked_turns = 0;       //  How long it goes on with a move already.
    bool lost_item = false;
    bool healed = false;            //  By Regenerator, as it goes out.
    bool big = false;               //  Its HP is still that of the Dynamax.
    std::vector<M> chosen;          //  The moves it chose since it came in.
    int items = 0;                  //  How often its item changed since then.

    //  This turn
    bool dealt = false;             //  It did damage,
    bool paid = false;              //  and Life Orb hurt it.
    bool ate = false;               //  Leftovers
    bool low = false;               //  When the moves were done: less than all of its HP,
    bool toxic = false;             //  and the poison still has to hurt it.
    bool rocks_due = false;         //  It came in on Stealth Rock, and that did nothing so far.
};

struct Choosable{
    uint8_t code = PASS;            //  For the battle in the head.
    std::string choice;             //  For the server.
    std::string text;               //  For the user.
};

struct Worlds{
    explicit Worlds(const Dex& dex) : builds(dex){}
    Builds builds;                  //  The states point into it.
    std::vector<State> states;
};


class Tracker{
public:
    //  "random": the teams are those of the random battles.
    Tracker(std::shared_ptr<const Dex> dex, bool random);

    //  True: a choice is asked for.
    bool line(const std::string& text);

    enum class Asked{ NOTHING, MOVE, SWITCH, TEAM, REVIVE };
    Asked asked() const{ return m_asked; }
    int request_id() const{ return m_request_id; }
    const std::vector<Choosable>& options() const{ return m_options; }
    //  The server does not say whether it can switch: that would give an ability away.
    bool maybe_trapped() const{ return m_maybe_trapped; }

    //  The battle as it could be, "count" times.
    std::unique_ptr<Worlds> worlds(size_t count, Random& random) const;
    //  0 or 1: the side in those states. -1: not known yet.
    int me() const{ return m_me; }

    const std::vector<Seen>& team(int side) const{ return m_teams[side]; }
    const SeenActive& out(int side) const{ return m_out[side]; }
    int slot_of(int side) const{ return m_slot[side]; }
    int team_size(int side) const{ return m_team_size[side]; }
    int turn() const{ return m_turn; }
    const std::string& player(int side) const{ return m_players[side]; }
    const Dex& dex() const{ return *m_dex; }
    std::string describe() const;

    bool ended = false;
    bool tie = false;
    std::string winner;

private:
    struct Line;

    //  What the lines say
    void read(const Line& line);
    void read_change(const Line& line);
    void read_field(const Line& line);
    void read_request(const std::string& json);
    void read_team(const Line& line);
    void come_in(const Line& line);
    void unmask(const Line& line);
    void moved(const Line& line);
    void could_not(const Line& line);
    void start(const Line& line);
    void end(const Line& line);
    void activate(const Line& line);
    void read_item(const Line& line);
    void read_ability(const Line& line);
    void because(const Line& line);     //  Of what: "[from] ability: Rough Skin"
    void after_turn();
    void next_turn();
    void noticed();                     //  What did not happen.
    void condition(Seen& mon, const std::string& text);
    void details(Seen& mon, const std::string& text);
    void knows_move(Seen& mon, M move, int uses);
    void knows_item(int side, Seen& mon, I item);
    void knows_ability(int side, Seen& mon, A ability);
    Seen* find(const std::string& ident, int* side = nullptr);
    Seen* at(int side);
    I item_of(int side);
    A ability_of(int side);
    uint16_t species_of(const std::string& name, Seen* mon) const;

    //  What it could be
    KnownSet guess(const Seen& mon, Random& random) const;
    KnownSet own_set(const Seen& mon) const;
    void put_team(State& state, int side, std::vector<int>& places, Worlds& worlds, Random& random) const;
    void put_active(State& state, int side, const std::vector<int> places[2], Random& random) const;
    uint8_t guess_move(State& state, int side, Random& random) const;

    std::shared_ptr<const Dex> m_dex;
    const bool m_random;
    int m_me = -1;
    std::string m_players[2];
    std::vector<Seen> m_teams[2];
    int m_team_size[2] = {6, 6};
    int m_slot[2] = {-1, -1};
    SeenActive m_out[2];
    Seen m_before[2];               //  As it was before it came in, in case it was an Illusion.
    Side m_sides[2];                //  Only what lies on the field of each.
    State m_field;                  //  Only the weather and so on.
    int m_turn = 0;
    int m_mover = -1;               //  Whose move the lines are about.
    bool m_late = false;            //  What comes after the moves of this turn is done.
    bool m_preview = false;         //  The teams were shown before the battle.
    bool m_no_special[2] = {false, false};      //  Dynamax and Terastallization: not in this format.

    Asked m_asked = Asked::NOTHING;
    int m_request_id = 0;
    bool m_maybe_trapped = false;
    std::vector<Choosable> m_options;
};



}
}
}
#endif
