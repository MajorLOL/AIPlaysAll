/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: what the RNG programs do
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Two hunts that look into the memory of the game (AIPlaysAll_3DSMemory.h), and
 *  never write in it:
 *
 *    ShinyHunt       reads the seed and the place in the row of numbers, finds out
 *                    who blinks when, and presses A at the moment that makes the
 *                    Pokemon shiny. When another one comes it works out by how much
 *                    the press was off, resets, and tries again.
 *    TrainerIdHunt   at the keyboard for the name of a new game: goes on through the
 *                    row until the wanted ID is next.
 *
 *  Where things are in the memory (version 1.2 of the games) is what 3DSRNGTool,
 *  PokeReader and PKMN-NTR all say; no code of the last two is here.
 *
 *  All that touches the 3DS goes through Console, so the tests let the hunts play
 *  against a made-up game. Nothing in this file knows a window or Qt.
 *
 *  Experimental: not tried on a 3DS yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_UsumGame_H
#define PokemonAutomation_AIPlaysAll_UsumGame_H

#include <stddef.h>
#include <stdint.h>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_UsumRng.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumRng{


//  ---- The memory of the game

//  The name of the game's process, for both games.
extern const char* const PROCESS_NAME;

namespace Address{
    constexpr uint32_t SEED = 0x32663bf0;
    //  The last four words of the generator's state, and the index after it.
    constexpr uint32_t STATE_END = 0x330d3f88;
    //  TID, SID (2 bytes each), the game (32: Ultra Sun, 33: Ultra Moon), and
    //  whether the player is a girl.
    constexpr uint32_t TRAINER = 0x33012818;
    //  Six places.
    constexpr uint32_t PARTY = 0x33f7fa44;
    constexpr uint32_t PARTY_NEXT = 484;
    //  The one that the battle is with.
    constexpr uint32_t WILD = 0x3002f9a0;
}

//  A Pokemon as it is in the memory: 232 bytes, scrambled.
constexpr size_t POKEMON_BYTES = 232;
struct SeenPokemon{
    uint16_t species = 0;
    uint16_t tid = 0;
    uint16_t sid = 0;
    uint32_t ec = 0;
    uint32_t pid = 0;
    uint8_t nature = 0;
    //  HP, Attack, Defense, Sp. Atk, Sp. Def, Speed.
    std::array<uint8_t, 6> ivs{};
};
//  std::nullopt: no Pokemon is there.
std::optional<SeenPokemon> unscramble(const std::vector<uint8_t>& bytes);
bool is_shiny(uint32_t pid, uint16_t tsv);


//  ---- The 3DS

struct Press{
    //  By the names of ThreeDS::PadState.
    std::vector<std::string> buttons;
    //  The circle pad up.
    bool up = false;
    //  The lower screen, -1: not touched.
    int touch_x = -1;
    int touch_y = -1;
    //  The circle pad to any side: -1 to 1, right and up are more.
    double pad_x = 0;
    double pad_y = 0;
};

class Console{
public:
    virtual ~Console() = default;

    //  A clock in milliseconds, which stands still while the game does.
    virtual double now() = 0;
    //  One that never stands still, for how long something took.
    virtual double real_ms(){ return now(); }
    //  (Throws when the program is stopped.)
    virtual void wait(double ms) = 0;
    //  The same, to the millisecond. (It can cost a processor core.)
    virtual void wait_exactly(double ms){ wait(ms); }
    //  Holds it for so long. The console gets it at the start of the call.
    virtual void press(const Press& what, int hold_ms) = 0;

    //  Looks for the game and gets into its memory. False: it does not run.
    virtual bool find_game() = 0;
    //  False: the game is gone (it was closed, or was reset). "ms": when it was
    //  read, on the clock of now(). Gives ConnectionLost when it cannot get back to it.
    virtual bool read(uint32_t address, size_t size, std::vector<uint8_t>& bytes, double& ms) = 0;
    //  The first place with these bytes, from "address" on. False: it is nowhere in so
    //  many bytes, or the 3DS cannot search. (That is done by the 3DS itself: for some
    //  megabytes it takes a while.)
    virtual bool search(uint32_t address, uint32_t length, const std::vector<uint8_t>& what, uint32_t& found){
        (void)address;
        (void)length;
        (void)what;
        (void)found;
        return false;
    }

    enum class Say{ PLAIN, STEP, GOOD, BAD };
    virtual void log(const std::string& text, Say how) = 0;
    //  For the counters of the program.
    enum class Count{ RESET, SHINY, OTHER, NOTHING_CAME };
    virtual void count(Count what) = 0;
};

//  What can be read of the game that runs now, in lines for the report of a tester.
//  "press_home": tries the buttons too, with HOME there and back, when the player
//  stands in the world. No ID and no address of the 3DS is in it.
std::vector<std::string> look_at_the_game(Console& console, bool press_home);

//  Why a hunt cannot go on, for the user.
struct Trouble{
    std::string message;
};
//  The game may go on, but the program cannot see it any more.
struct ConnectionLost : public Trouble{};


//  The game that runs: its seed, and its place in the row.
class RunningGame{
public:
    explicit RunningGame(Console& console);

    //  Looks for it for at most "msec". Gives Trouble when there is no game, or not
    //  one whose memory is as expected.
    void open(int msec);

    //  These throw Gone when the game is not there any more.
    struct Gone{};
    //  The place in the row, and when it was read.
    size_t place(double& ms);
    struct Player{
        uint16_t tid = 0;
        uint16_t sid = 0;
        uint8_t game = 0;
        bool girl = false;

        uint32_t both() const{ return tid | ((uint32_t)sid << 16); }
        Version version() const;
    };
    Player player();
    std::optional<SeenPokemon> pokemon(uint32_t address);

    //  The numbers go on by themselves: the player stands in the world.
    bool numbers_run();

    Numbers& numbers(){ return *m_numbers; }

private:
    std::vector<uint8_t> get(uint32_t address, size_t size, double& ms);
    std::optional<size_t> try_place(Numbers& numbers, size_t from, size_t most, double& ms);

private:
    Console& m_console;
    std::unique_ptr<Numbers> m_numbers;
    size_t m_place = 0;
};


//  ---- The hunt for a shiny

struct ShinySettings{
    const Encounter* encounter = nullptr;
    bool shiny_charm = false;
    //  The nature of the Pokemon at the front, when that has Synchronize. -1: no.
    int synchronize = -1;
    //  Only a shiny with this nature. -1: any.
    int nature = -1;
    //  From where the game was saved: presses of A until the last screen before the
    //  Pokemon comes, and the wait after each.
    int talk_presses = 0;
    int talk_ms = 1500;
    //  False: only says when, and the user presses (also the talk_presses) and resets.
    bool press_it = true;
    //  Resets the game first. False: it is ready at the save.
    bool reset_first = false;
    int title_ms = 9000;
    //  No shiny within this time: another seed.
    int longest_wait_s = 900;
    //  0: no limit.
    int most_resets = 0;
    //  How long before the moment the press is sent, to begin with.
    double lead_ms = 10;
};

//  Why this Pokemon came: at which tick after the planned one the press arrived, and
//  how many ticks longer than in the list it took. std::nullopt: it is not one that
//  can come here.
struct Why{
    int64_t late = 0;
    int correction = 0;
    bool other_charm = false;
};
std::optional<Why> why_this_one(
    const Encounter& encounter, Trainer trainer, Numbers& numbers,
    Follower& follower, int64_t planned, const SeenPokemon& seen
);

class ShinyHunt{
public:
    ShinyHunt(Console& console, const ShinySettings& settings);

    //  The shiny that came, or std::nullopt when the resets are over.
    std::optional<SeenPokemon> run();

    //  How long before the moment a press has to be sent, as it was learned.
    double lead_ms() const{ return m_lead_ms; }

private:
    //  STRANGE: another one, that does not come out of the numbers. NOT_IN: the player
    //  did not get into the world. TOO_EARLY: one came before the program pressed.
    //  UNCLEAR: it is not clear who blinks.
    enum class Outcome{ SHINY, OTHER, STRANGE, NOTHING_CAME, NO_SHINY_NEAR, NOT_IN, TOO_EARLY, UNCLEAR, GONE };

    void reset();
    //  std::nullopt: the player stands in the world.
    std::optional<Outcome> walk_in(SeenPokemon& seen);
    Outcome one_round(SeenPokemon& seen);
    //  Follows the game up to the moment of a shiny, and presses. Else why not.
    std::optional<Outcome> wait_and_press(Follower& follower, const Trainer& trainer, Moment& moment, SeenPokemon& seen);
    std::optional<SeenPokemon> wait_for_pokemon(const std::vector<uint32_t>& before);
    //  Did one come that the program did not press for? SHINY or TOO_EARLY.
    std::optional<Outcome> came_by_itself(SeenPokemon& seen);
    std::optional<SeenPokemon> new_pokemon(const std::vector<uint32_t>& before);
    std::vector<uint32_t> pokemon_now();
    void learn(double late);

    void say(const std::string& text, Console::Say how = Console::Say::PLAIN){ m_console.log(text, how); }

private:
    Console& m_console;
    const ShinySettings m_settings;
    RunningGame m_game;
    bool m_step;                    //  A step makes it come, instead of A.
    bool m_shiny_charm;             //  As a Pokemon that came has shown, when it did.
    bool m_skipped = false;         //  A shiny of this round went by: a reading took too long.
    double m_lead_ms;
    std::vector<double> m_leads;    //  what the lead should have been, each time
    bool m_said_people = false;
    //  Those that were there when this round began.
    std::vector<uint32_t> m_at_start;
    //  How often one came too early, in all.
    int m_came_early = 0;
};


//  ---- The trainer ID

struct TrainerIdSettings{
    //  Six digits, a star for any.
    std::vector<std::string> patterns;
    //  -1: any.
    int tsv = -1;
    //  The key for "done" is at another place on that keyboard.
    bool japanese = false;
    //  Added to every wait of a round.
    int slower_ms = 0;
    //  The ID comes from a number this many places further than is expected.
    int correction = 0;
    int longest_minutes = 600;
};

bool id_wanted(const TrainerIdSettings& settings, const TrainerId& id);

//  What a round takes.
double round_ms(const TrainerIdSettings& settings);

class TrainerIdHunt{
public:
    TrainerIdHunt(Console& console, const TrainerIdSettings& settings);

    //  Goes to the wanted ID, and gives it. The keyboard is on the screen then, for
    //  the user to type the name. std::nullopt: none within the time.
    std::optional<TrainerId> run();

    //  Waits for the ID that the game gave, at most so long, and says whether it is
    //  the wanted one.
    std::optional<TrainerId> look_at_the_id(const TrainerId& wanted, int minutes);

private:
    Console& m_console;
    const TrainerIdSettings m_settings;
    RunningGame m_game;
    size_t m_target = 0;
    uint32_t m_before = 0;
};


std::string ivs_text(const std::array<uint8_t, 6>& ivs);
std::string time_text(double ms);


void add_tests_UsumGame(UnitTestDatabase& database);


}
}
}
#endif
