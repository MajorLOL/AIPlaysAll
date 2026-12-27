/*  AIPlaysAll AI Plays: challenge rules (Nuzlocke, a solo run and more)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  An AI that is asked to play a Nuzlocke forgets it, or finds a reason why this
 *  one time does not count. So the program keeps the book itself: who fainted,
 *  which areas are used, how high a level may be. It says before a button is
 *  pressed whether that breaks a rule, and why, in one sentence.
 *
 *  Nothing in here knows a game: Pokemon are known by a text that stays the same
 *  whatever their nickname, level or box is (the game's own number of one, made
 *  by the caller), areas by their name. What a program cannot see in its game, it
 *  can only ask of the AI: Run::rules_words() says which rules that are.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_Challenge_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_Challenge_H

#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace PokemonAutomation{
class JsonValue;
class UnitTestDatabase;
namespace AIPlaysAll{
namespace ClaudePlays{
namespace Challenge{


enum class Rule{
    FAINTED_IS_GONE,
    FIRST_OF_AREA,
    NICKNAMES,
    SOLO,
    NO_BATTLE_ITEMS,
    NO_BOUGHT_HEALING,
    LEVEL_LIMIT,
    SET_MODE,
    END_OF_RUN,
};

//  Which rules the player chose. All off: no challenge.
struct Rules{
    //  A Pokemon that fainted may not be used again.
    bool fainted_is_gone = false;
    //  Only the first wild Pokemon of each area may be caught. "species_clause":
    //  one of a family that the player has does not count as the first.
    //  "shiny_exception": a shiny may always be caught.
    bool first_of_area = false;
    bool species_clause = false;
    bool shiny_exception = false;
    //  Every Pokemon gets a nickname.
    bool nicknames = false;
    //  Only the starter fights. Others may come along for the HM moves.
    bool solo = false;
    //  No items in battle, except for a ball to catch with.
    bool no_battle_items = false;
    //  No healing items from a shop.
    bool no_bought_healing = false;
    //  Nobody above the highest level of the next gym leader.
    bool level_limit = false;
    //  No free switch when a trainer sends in the next Pokemon.
    bool set_mode = false;
    //  The session ends when all have fainted.
    bool end_of_run = false;

    bool any() const;
    bool has(Rule rule) const;
};

//  A few words for a rule ("only the starter fights").
const char* rule_name(Rule rule);
//  The rules that are on, in their order.
std::vector<Rule> rules_that_are_on(const Rules& rules);


//  A Pokemon, as the program sees it.
struct Monster{
    //  Stays the same whatever happens to it. Empty: not known, then nothing is
    //  kept of it.
    std::string id;
    //  Its number in the National Pokedex, 0: not known. And its name there.
    int species = 0;
    std::string species_name;
    std::string nickname;
    int level = 0;
    int hp = 0;
    int max_hp = 0;
    bool egg = false;
    bool shiny = false;

    //  "SPARKY (Pikachu)", or only the species when that is its name.
    std::string name() const;
};

//  The number of the first one of its family by evolution (Ivysaur and Venusaur:
//  1), of generations 1 to 3. The number itself for one that has no family.
int family_of(int species);


enum class Item{
    OTHER,          //  REPEL, a key item
    BALL,
    HEALING,        //  HP or a condition
    REVIVING,       //  Brings back one that fainted
    BATTLE_ONLY,    //  X ATTACK, GUARD SPEC.
    LEVEL_UP,       //  RARE CANDY
};


//  What the program wrote down. Saved between sessions.
struct State{
    struct Fallen{
        std::string name;
        int level = 0;
        std::string area;
    };
    struct Area{
        //  The first wild Pokemon there, and what came of it ("caught", "got away",
        //  "fainted"; empty: it is still there).
        std::string id;
        std::string name;
        std::string outcome;
    };
    //  By the id of the Pokemon.
    std::map<std::string, Fallen> fallen;
    //  By the name of the area.
    std::map<std::string, Area> areas;
    //  The families that the player has or had (family_of()).
    std::set<int> families;
    //  The starter's id and name.
    std::string starter;
    std::string starter_name;
    //  There was a ball in the bag once. Before that no area is used up.
    bool had_balls = false;
    //  Not empty: the run is over, and why.
    std::string over;

    bool operator==(const State& other) const;
};

JsonValue to_json(const State& state);
//  What cannot be read is left as it is in a new State.
State from_json(const JsonValue& json);

//  One file for a game, with a State for each trainer ("RED-01234-56789"). No
//  file, or none of that trainer: a new one. Both say in "problem" what went wrong
//  (empty: nothing).
State load_state(const std::string& path, const std::string& trainer, std::string& problem);
void save_state(const std::string& path, const std::string& trainer, const State& state, std::string& problem);


//  A run under way.
class Run{
public:
    explicit Run(const Rules& rules, State state = State());

    const Rules& rules() const{ return m_rules; }
    const State& state() const{ return m_state; }
    bool over() const{ return !m_state.over.empty(); }


    //  ---- What happens. Each gives a sentence or more for the AI and the log when
    //  that changes something, or nothing.

    //  The party as it is now ("area": where the player is, may be empty). One at 0
    //  HP has fainted.
    std::string saw_party(const std::vector<Monster>& party, const std::string& area);
    //  A wild Pokemon stands in front of the player (once for each).
    std::string wild_battle(const std::string& area, const Monster& foe);
    //  ... and is not there any more: "caught", "got away" or "fainted".
    std::string wild_battle_over(const std::string& area, const Monster& foe, const std::string& outcome);
    //  All fainted: the game sent the player back and healed the party.
    std::string all_fainted(const std::vector<Monster>& party, const std::string& area);
    //  There is a ball in the bag.
    void saw_balls(){ m_state.had_balls = true; }
    //  The player had this species before the challenge began.
    void owns(int species){ m_state.families.insert(family_of(species)); }
    //  The families that a starter is of (SOLO). The first of the party that is of
    //  one of them is taken for the starter, otherwise the first of the party.
    void set_starters(std::set<int> families){ m_starters = std::move(families); }


    //  ---- What may be done. Empty: it may; otherwise why not, in one sentence that
    //  names the rule. "limit": the highest level there may be now, 0: none.

    bool is_gone(const Monster& monster) const;
    //  To fight with it.
    std::string why_not_fight(const Monster& monster, int limit) const;
    //  To send it in. When it is not a choice ("forced": the one before fainted)
    //  and nobody of the party may fight, anyone may: the game goes on no other way.
    std::string why_not_send(
        const Monster& monster, const std::vector<Monster>& party, bool forced, int limit
    ) const;
    //  To throw a ball at it.
    std::string why_not_catch(const std::string& area, const Monster& foe) const;
    std::string why_not_use(Item item, bool in_battle) const;
    //  On that one: RARE CANDY.
    std::string why_not_use_on(Item item, const Monster& monster, int limit) const;
    std::string why_not_buy(Item item) const;
    //  To have all of them healed: that brings back the ones that fainted.
    std::string why_not_heal(const std::vector<Monster>& party) const;
    //  To say YES to "will you change Pokemon?", and NO to a nickname.
    std::string why_no_free_switch() const;
    std::string why_no_nameless() const;

    //  The first wild Pokemon of this area is still to come, and may be caught.
    bool area_is_free(const std::string& area) const;
    //  Of the ones that can fight (HP, no egg) at least one that may.
    bool somebody_may_fight(const std::vector<Monster>& party, int limit) const;


    //  ---- In words

    //  For the AI's instructions: the rules, and which of them the program keeps by
    //  itself ("kept"); the others are up to the AI.
    std::string rules_words(const std::set<Rule>& kept) const;
    //  How it stands, for the AI at the start of a conversation. Empty: nothing yet.
    std::string state_words(const std::string& area, int limit) const;
    //  One line for the log.
    std::string report() const;

private:
    bool has_family(const Monster& monster) const;
    bool everybody_is_gone(const std::vector<Monster>& party) const;

    Rules m_rules;
    State m_state;
    std::set<int> m_starters;
    //  Seen without a nickname in this session: said once.
    std::set<std::string> m_nameless;
};


}

void add_tests_Challenge(UnitTestDatabase& database);

}
}
}
#endif
