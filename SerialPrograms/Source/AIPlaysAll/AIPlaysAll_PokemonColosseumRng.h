/*  AIPlaysAll Pokemon Colosseum: the random number generator
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Calculations only, no controller and no video.
 *
 *  Everything in Pokemon Colosseum comes from one row of numbers: a linear
 *  congruential generator with a state of 32 bits (the players call the state
 *  the "seed"), the same one as in Pokemon XD. It begins at a value of the
 *  console's clock, so nobody can say beforehand where it is. But "Battle Now"
 *  shows a random trainer (Wes, Seth or Thomas) with one of eight random teams,
 *  and that is a function of the state alone: eight of them in a row tell which
 *  of the 2^32 states it was (colosseum_find_state()).
 *
 *  From there on everything can be calculated: the next teams, the Trainer ID,
 *  Secret ID, Umbreon and Espeon of a new game, and a Shadow Pokemon. And
 *  because each look at a team moves the generator by a known number of steps,
 *  the right teams bring it to a wanted state (ColosseumPlanner).
 *
 *  What can be shiny: the Shadow Pokemon, but not the Ho-Oh of Mt. Battle.
 *  Umbreon, Espeon and the traded Plusle can not: the game rolls again when
 *  they would be.
 *
 *  The teams, the Shadow Pokemon and the order of the numbers come from
 *  PokemonCoRNGLibrary by yatsuna827 (MIT), the steps before a battle from the
 *  same author's CoSearch (MIT).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonColosseumRng_H
#define PokemonAutomation_AIPlaysAll_PokemonColosseumRng_H

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_PokemonOrreSeedSearch.h"
#include "AIPlaysAll_PokemonXdEevee.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//
//  Battle Now
//

//  The four choices of a single battle, from top to bottom.
enum class ColosseumRank{
    ULTIMATE,
    HARD,
    NORMAL,
    EASY,
};
constexpr size_t COLOSSEUM_RANKS = 4;
const std::string& colosseum_rank_name(ColosseumRank rank);

//  "Wes", "Seth" and "Thomas".
const std::array<std::string, 3>& colosseum_trainers();

//  The six Pokemon of a team (0 to 7), as the game lists them.
std::array<std::string, 6> colosseum_team(ColosseumRank rank, int team);

//  What the screen shows after a choice.
struct ColosseumTeam{
    int trainer = 0;    //  0 to 2
    int team = 0;       //  0 to 7

    bool operator==(const ColosseumTeam&) const = default;
};
//  "Wes with Metagross, Cradily, ..."
std::string colosseum_team_text(ColosseumRank rank, const ColosseumTeam& team);
//  "Wes Metagross"
std::string colosseum_team_short(ColosseumRank rank, const ColosseumTeam& team);

struct ColosseumRoll{
    ColosseumTeam seen;
    int opponent = 0;
    uint32_t end = 0;       //  The state after it.
    uint32_t steps = 0;
};
ColosseumRoll colosseum_roll(uint32_t state, ColosseumRank rank = ColosseumRank::ULTIMATE);


//  Which team is in a text that was read from the screen?
//
//  "trainer" and "team" are -1 when that part is not certain: a name that was
//  read has to belong to one trainer or one team only, and at least two names
//  of a team must be there ("names" says how many).
struct ColosseumTeamRead{
    int trainer = -1;
    int team = -1;
    int names = 0;

    bool certain() const{ return trainer >= 0 && team >= 0; }
};
ColosseumTeamRead colosseum_read_team(const std::string& text, ColosseumRank rank = ColosseumRank::ULTIMATE);

//  "Wes Metagross, Seth Entei, ...": teams that the player wrote down, each one
//  with the trainer and the first Pokemon. Returns what is wrong with it, or
//  nothing.
std::string colosseum_typed_teams(std::vector<ColosseumTeam>& teams, const std::string& typed);


//
//  Finding the state
//

struct ColosseumFound{
    uint32_t state = 0;     //  After the last team.
    size_t fits = 0;        //  This many of the last teams fit.
};
struct ColosseumStates{
    std::vector<ColosseumFound> states;     //  The ones that fit best come first.
    bool complete = false;                  //  False: it was stopped.
};

//  Fewer teams than this say too little, and with this many there is one state
//  left in 24 of 25 cases. One more team confirms it.
constexpr size_t COLOSSEUM_FEWEST_TEAMS = 7;
constexpr size_t COLOSSEUM_ENOUGH_TEAMS = 8;
constexpr size_t COLOSSEUM_MOST_TEAMS = 16;

//  All states in which these teams (Ultimate, the first one first) can end.
//  It also finds the ones in which only the last teams fit, seven at least: then
//  one was read wrong, or something else took numbers in between.
//
//  The whole circle of 2^32 states is walked once, from the back to the front.
//  "part": only a part of it, for the tests (first piece, number of pieces, out
//  of COLOSSEUM_PIECES).
constexpr uint32_t COLOSSEUM_PIECES = 4096;
ColosseumStates colosseum_find_state(
    const std::vector<ColosseumTeam>& teams,
    const OrreSearchProgress& progress = nullptr,
    size_t threads = orre_search_threads(),
    std::optional<std::pair<uint32_t, uint32_t>> part = std::nullopt
);


//
//  Pokemon
//

struct ColosseumPokemon{
    uint32_t pid = 0;
    int nature = 0;         //  0 to 24, as in xd_nature_names().
    int gender = 0;         //  0: none, 1: male, 2: female.
    int ability = 0;
    XdStats ivs{};
    XdStats stats{};

    bool shiny(uint16_t trainer_id, uint16_t secret_id) const;
    //  "Sassy, male, IVs 1/2/3/4/5/6"
    std::string to_str() const;
};

struct ColosseumWish{
    int nature = -1;        //  -1: any.
    XdStats min_ivs{};

    bool fits(const ColosseumPokemon& pokemon) const;
};

//  "31/0/20/0/0/31" or "31, 0, 20, ..." as six numbers. False: it is something
//  else. Nothing typed: "empty", six times.
bool colosseum_typed_numbers(XdStats& numbers, const std::string& typed, int empty);


//
//  A new game
//

struct ColosseumNewGame{
    uint16_t trainer_id = 0;
    uint16_t secret_id = 0;
    ColosseumPokemon umbreon;   //  Level 26
    ColosseumPokemon espeon;    //  Level 25
};
//  "state": when the name is confirmed.
ColosseumNewGame colosseum_new_game(uint32_t state);

//  While the screen for the name is open, the generator moves with every picture
//  of the television: one step, or five when the next number is small. So not
//  every state is passed. The pictures are the ones of 60 Hz (exactly 59.94).
uint32_t colosseum_name_screen_step(uint32_t state);
constexpr double COLOSSEUM_NAME_STEPS_PER_SECOND = 60 / 1.001;
//  Can the generator stop on this state there at all?
bool colosseum_name_screen_reaches(uint32_t state);

struct ColosseumNewGameWish{
    std::vector<uint16_t> trainer_ids;  //  Empty: any.
    ColosseumWish umbreon;
    ColosseumWish espeon;

    bool fits(const ColosseumNewGame& game) const;
};

//  The Secret IDs that can belong to a save: from its Trainer ID and what is
//  known of the Umbreon and the Espeon it began with. "ivs" or the stats they
//  had when they came (-1: not known).
struct ColosseumStarterSeen{
    int nature = -1;
    XdStats numbers{{-1, -1, -1, -1, -1, -1}};
    bool numbers_are_ivs = false;

    bool known() const;
    bool fits(const ColosseumPokemon& pokemon) const;
};
std::vector<ColosseumNewGame> colosseum_secret_ids(
    uint16_t trainer_id, const ColosseumStarterSeen& umbreon, const ColosseumStarterSeen& espeon
);


//
//  Shadow Pokemon, and the one that is traded
//

enum class ColosseumPlace{
    //  Nothing else takes numbers on the way to the battle, or nearly nothing.
    QUIET,
    //  People or the building itself take numbers all the time.
    NOISY,
    //  It comes after other battles.
    AFTER_BATTLES,
};

struct ColosseumTarget{
    std::string slug;
    std::string name;
    int level = 0;
    ColosseumPlace place = ColosseumPlace::QUIET;
    //  Steps the game takes itself between the last A and the Pokemon.
    //  "steps_known": other players counted them. If not, it is what most
    //  battles need.
    int steps = 0;
    bool steps_known = false;
    //  From an e-card: the Japanese game only.
    bool japanese_only = false;
    //  The traded Plusle: it is no Shadow Pokemon.
    bool trade = false;

    bool can_be_shiny() const{ return !trade; }
};
//  In the order of the alphabet.
const std::vector<ColosseumTarget>& colosseum_targets();
const ColosseumTarget& colosseum_target(const std::string& slug);

//  "state": when the game begins to make the opponent's team.
ColosseumPokemon colosseum_target_pokemon(const std::string& slug, uint32_t state);

struct ColosseumTargetWish{
    std::string slug;
    ColosseumWish wish;
    bool shiny = false;
    uint16_t trainer_id = 0;
    uint16_t secret_id = 0;
};


//
//  The way to a wanted state
//

struct ColosseumPlan{
    //  Look at one team of each of these.
    std::vector<ColosseumRank> looks;
    //  The state in the main menu, after them.
    uint32_t menu = 0;

    //  A new game: confirm the name after this many steps of its screen.
    uint32_t name_steps = 0;
    ColosseumNewGame new_game;

    //  A Shadow Pokemon: open the Snag List this many times, then press A on the
    //  trainer.
    int snag_list = 0;
    ColosseumPokemon pokemon;

    //  The state that gives it.
    uint32_t target = 0;
};

class ColosseumPlanner{
public:
    //  "progress" is called now and then while it searches: false stops it.
    using Alive = std::function<bool()>;

    //  "most_looks": the longest way. "seconds_per_look": to compare ways.
    ColosseumPlanner(size_t most_looks, double seconds_per_look);

    //  The new game with the shortest way. "min_steps" and "max_steps" on the
    //  name screen. "parity": 0 or 1, only an even or an odd number of them.
    std::optional<ColosseumPlan> new_game(
        uint32_t state, const ColosseumNewGameWish& wish,
        uint32_t min_steps, uint32_t max_steps, int parity = -1,
        const Alive& alive = nullptr
    ) const;

    //  "steps": what the game takes between the last A and the Pokemon.
    std::optional<ColosseumPlan> pokemon(
        uint32_t state, const ColosseumTargetWish& wish, int64_t steps,
        const Alive& alive = nullptr
    ) const;

private:
    size_t m_most_looks;
    double m_seconds_per_look;
};

//  The state after the Snag List was opened and closed: 7 steps, rarely 9 or 11.
uint32_t colosseum_snag_list(uint32_t state);


//
//  How far off was it?
//

//  The new game began "steps" further on the name screen than planned (or
//  earlier: negative). The one that is the closest comes first.
std::vector<int> colosseum_new_game_off(
    uint32_t menu, uint32_t name_steps, uint16_t trainer_id, uint32_t range = 1500
);

//  The Pokemon was made "steps" later than planned. "stats" and "gender": what
//  the summary says (-1: not known).
std::vector<int> colosseum_pokemon_off(
    const std::string& slug, uint32_t target, const XdStats& stats, int gender = -1, uint32_t range = 40000
);


void add_tests_PokemonColosseumRng(UnitTestDatabase& database);



}
}
#endif
