/*  AIPlaysAll Pokemon XD: the random number generator
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Everything that is random in Pokemon XD comes from one generator, the same
 *  as in the other GameCube games (AIPlaysAll_PokemonXdEevee.h). In the main
 *  menu and in VS Mode it stands still, and only what the player does there
 *  moves it on, by a number of steps that can be calculated:
 *
 *    - VS Mode > Quick Battle, against the computer: each time the teams are
 *      shown they are new. They follow from the state alone, with their HP, so
 *      a few of them in a row tell the state (XdQuickTracker).
 *    - Going from VS Mode into Quick Battle.
 *    - The options: changing Rumble and saving, 40 steps.
 *    - European version: going into the name screen of a new game, 2 steps. (In
 *      the others the generator runs on in that screen.)
 *
 *  So a wanted state can be reached by counting, without any timing
 *  (xd_plan_menus()). What comes from a state: a new game (its Trainer ID and
 *  Eevee: xd_new_game()), a Shadow Pokemon (xd_shadow_pokemon()), or one that
 *  is given to the player (xd_gift_pokemon()).
 *
 *  The numbers and the order of the calls come from PokemonXDRNGLibrary and
 *  xddb of yatsuna827 (MIT, see CREDITS.md). Their test values are in the tests
 *  here. It has no controller and no video.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonXdRng_H
#define PokemonAutomation_AIPlaysAll_PokemonXdRng_H

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_PokemonOrreSeedSearch.h"
#include "AIPlaysAll_PokemonXdEevee.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  "TSV": the Trainer ID and the Secret ID of the player, xor. The game makes
//  no shiny Pokemon for these teams, so with it a number more is used now and
//  then. This one: not known, or no save yet.
constexpr uint32_t XD_NO_TSV = 0x10000;


//
//  Quick Battle, against the computer, on Ultimate
//

//  The five teams of the player and the five of the computer.
constexpr size_t XD_QUICK_TEAMS = 5;
struct XdQuickTeam{
    std::array<const char*, 2> names;
    //  Their HP without IVs and EVs. At most 94 more.
    std::array<int, 2> hp;
};
constexpr int XD_QUICK_MOST_HP = 94;
const std::array<XdQuickTeam, XD_QUICK_TEAMS>& xd_quick_player_teams();
const std::array<XdQuickTeam, XD_QUICK_TEAMS>& xd_quick_enemy_teams();

struct XdQuickBattle{
    int player = 0;         //  Which team, 0 to 4.
    int enemy = 0;
    //  The two of the player, the two of the computer.
    std::array<int, 4> hp{};
    //  The two halves of the PID, xor.
    std::array<uint16_t, 4> psv{};
    //  The state of the generator after it.
    uint32_t after = 0;

    std::string to_str() const;
};
//  The teams that come next.
XdQuickBattle xd_quick_battle(uint32_t state, uint32_t tsv = XD_NO_TSV);

//  From VS Mode into Quick Battle, before a team is shown: the state after it.
uint32_t xd_enter_quick_battle(uint32_t state, uint32_t tsv = XD_NO_TSV);


//  What was read on the screen with the two teams.
struct XdQuickSeen{
    int player = -1;        //  -1: not read.
    int enemy = -1;
    //  Every number that can be somebody's HP. Which one belongs to whom is
    //  not known: that depends on how the screen looks.
    std::vector<int> numbers;

    //  Both teams, and for each of the four at least one number.
    bool complete() const;
    std::string to_str() const;
};
//  "texts": what was read, in one piece or in several that overlap.
XdQuickSeen xd_read_quick_battle(const std::vector<std::string>& texts);

//  How many of the four HP were not read. 5: other teams.
int xd_quick_misses(const XdQuickBattle& battle, const XdQuickSeen& seen);

//  All states after these teams, which came one after the other. "misses": this
//  many HP may have been read wrong, all together. It looks at the lower 24
//  bits first, which decide all HP, and takes less than a second or two. That
//  leaves out what happens once in thousands of times (a Pokemon that would have
//  been shiny): "everything" tries all 2^32 states.
OrreSeeds xd_find_states(
    const std::vector<XdQuickSeen>& rolls, int misses, uint32_t tsv = XD_NO_TSV,
    bool everything = false, const OrreSearchProgress& progress = nullptr
);


//  Follows the generator from one pair of teams to the next.
class XdQuickTracker{
public:
    explicit XdQuickTracker(uint32_t tsv = XD_NO_TSV) : m_tsv(tsv){}

    enum class Outcome{
        MORE,           //  Not known yet: more teams are needed.
        FOUND,          //  Now it is known.
        FITS,           //  It was known, and these teams were expected.
        SAME,           //  Still the teams from before.
        SKIPPED,        //  Known, but teams were missed in between, or the TSV was not.
        LOST,           //  Known until now, but these teams do not fit: it begins again.
    };
    Outcome add(const XdQuickSeen& seen, const OrreSearchProgress& progress = nullptr);

    //  After the teams that are on the screen now.
    std::optional<uint32_t> state() const{ return m_state; }
    uint32_t tsv() const{ return m_tsv; }
    //  How many teams in a row came as expected.
    int confirmed() const{ return m_confirmed; }
    //  Not known yet: this many states are left. 0: none fits so far.
    size_t left() const{ return m_left; }
    //  Which teams are on the screen now, when that is known.
    const std::optional<XdQuickBattle>& shown() const{ return m_shown; }

    //  Something other than new teams moved the generator to this state.
    void moved_to(uint32_t state);
    void forget();

private:
    std::vector<XdQuickSeen> m_seen;
    std::optional<uint32_t> m_state;
    std::optional<XdQuickBattle> m_shown;
    uint32_t m_tsv;
    int m_confirmed = 0;
    size_t m_left = 0;
};


//
//  Counting to a state
//

//  (One byte: the planner keeps millions of them.)
enum class XdMenuAction : uint8_t{
    ROLL,               //  Quick Battle: back, and again to the teams.
    LEAVE,              //  From Quick Battle to the main menu.
    ENTER,              //  From the main menu to VS Mode and into Quick Battle.
    RUMBLE_SAVE,        //  Main menu, options: change Rumble and save.
    NAME_SCREEN,        //  Main menu, new game: into the name screen, and back.
};
constexpr uint32_t XD_RUMBLE_SAVE_STEPS = 40;
constexpr uint32_t XD_NAME_SCREEN_STEPS = 2;

//  What each of them costs, in seconds. The plan with the lowest sum is taken,
//  so what the player has to do by hand gets a high price, and going in again the
//  highest: for that the player has to come back halfway.
struct XdMenuCosts{
    double roll = 5;
    double leave = 10;
    double enter = 300;
    double rumble_save = 40;
    double name_screen = 25;
    //  Only the European version counts there.
    bool name_screens = false;
};

struct XdMenuStep{
    XdMenuAction action = XdMenuAction::ROLL;
    uint32_t times = 1;
};
struct XdMenuPlan{
    //  In this order. The last one ends in the main menu.
    std::vector<XdMenuStep> steps;
    //  The state in the main menu at the end, and how far that is from the begin.
    uint32_t state = 0;
    uint32_t distance = 0;
    double cost = 0;

    uint32_t count(XdMenuAction action) const;
};
//  The cheapest way from the teams of a quick battle ("state" is the one after
//  them) to a state in the main menu that is "wanted". None: there is no way
//  that costs at most "max_cost", or it was stopped.
std::optional<XdMenuPlan> xd_plan_menus(
    uint32_t state, const std::function<bool(uint32_t state)>& wanted,
    const XdMenuCosts& costs, double max_cost, uint32_t tsv = XD_NO_TSV,
    const OrreSearchProgress& progress = nullptr
);


//
//  What to count to
//

struct XdPokemon{
    uint32_t pid = 0;
    XdStats ivs{};
    int nature = 0;
    int ability = 0;                //  0 or 1.
    std::optional<bool> male;       //  Nothing: it has no gender.

    std::string to_str() const;
};

//  "12345, 777, 10000-10099". Nothing: it is not a list of IDs.
std::optional<std::vector<std::pair<uint16_t, uint16_t>>> xd_parse_ids(const std::string& text);
//  "20/0/20/25/20/31", HP, Attack, Defense, Sp. Atk, Sp. Def and Speed. No text:
//  six times 0. Nothing: it is something else.
std::optional<XdStats> xd_parse_ivs(const std::string& text);
//  "12345/54321", the Trainer ID and the Secret ID: the TSV. No text: XD_NO_TSV.
std::optional<uint32_t> xd_parse_tsv(const std::string& text);


//  All 83, in the order in which the story brings them. They are never shiny.
struct XdShadow{
    //  A Pokemon that the same trainer has before it, which is made first. The
    //  game makes PIDs until one has this nature and this gender.
    struct Before{
        int nature = -1;            //  -1: a Shadow Pokemon, with any.
        int female_below = 0;       //  The lowest byte of the PID: a female one is below it. 0: any.
        bool female = false;
    };
    const char* name;
    int level;
    int female_below;               //  300: no gender.
    //  False: the Togepi, which is given to the player without a battle.
    bool battle;
    std::vector<Before> before;
};
const std::vector<XdShadow>& xd_shadows();

//  "state": where the generator is when the battle begins, just before the
//  first number of it, the camera. That is true for the first battle since the
//  game was started: one of the last two camera positions is not taken again.
//  "others_seen": the Shadow Pokemon before it were in a battle already, and are
//  not made again.
XdPokemon xd_shadow_pokemon(
    const XdShadow& shadow, uint32_t state, uint32_t tsv = XD_NO_TSV, bool others_seen = false
);


struct XdGift{
    const char* name;
    int level;
    int female_below;
    //  Numbers that are not used, before the IVs.
    uint32_t skip;
    //  It gets the player's Trainer ID. The others have one of their own.
    bool own_id;
};
//  The prize of Mt. Battle and the trades.
const std::vector<XdGift>& xd_gifts();
XdPokemon xd_gift_pokemon(const XdGift& gift, uint32_t state);


//
//  Learning how many steps the game takes by itself
//

//  A new game was started from "menu", the state in the main menu, and it was
//  expected that the state of the new game comes "expected" steps later. It has
//  this Trainer ID (and the Eevee this nature, -1: not known): how many steps
//  more or less it was. The closest one, up to "most" away.
std::optional<int64_t> xd_steps_off(
    uint32_t menu, uint32_t expected, uint16_t trainer_id, int nature, uint32_t most
);


void add_tests_PokemonXdRng(UnitTestDatabase& database);



}
}
#endif
