/*  AIPlaysAll Pokemon XD: the Eevee of a new game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  In Pokemon XD the moment on which the name of the player is confirmed
 *  decides the Trainer ID, the Secret ID and the Eevee of the new game, and
 *  with them if it is shiny. The numbers come one after the other from the
 *  random number generator of the GameCube's Pokemon games, a linear
 *  congruential generator:
 *
 *      Trainer ID, Secret ID, two that are not used, the two halves of the
 *      IVs, the ability, the two halves of the PID.
 *
 *  The order was found with shiny Eevees that players show in their videos
 *  (their ID, nature, gender and stats): seven of eight fit exactly, Japanese,
 *  American and European ones. They are in the tests
 *  (add_tests_PokemonXdEevee()).
 *
 *  So an Eevee can be calculated, and the shiny ones found: the ID and what
 *  the summary says of one Eevee tell where the generator was, and how many
 *  steps it makes in a second follows from two tries with different waits.
 *  XdEeveeHunt does that and says how long to wait in the next try. It has no
 *  controller and no video.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonXdEevee_H
#define PokemonAutomation_AIPlaysAll_PokemonXdEevee_H

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  The state of the generator after this many steps.
uint32_t xd_rng_advance(uint32_t state, uint32_t steps);

//  How many steps it is from one state to another one.
uint32_t xd_rng_steps(uint32_t from, uint32_t to);


//  HP, Attack, Defense, Sp. Atk, Sp. Def and Speed, as the summary lists them.
using XdStats = std::array<int, 6>;

struct XdEevee{
    uint16_t trainer_id = 0;
    uint16_t secret_id = 0;
    uint32_t pid = 0;
    XdStats ivs{};
    XdStats stats{};    //  At level 10.
    int nature = 0;     //  0 to 24, in the order of the games (Hardy to Quirky).
    bool male = true;
    bool shiny = false;
};

//  The new game that begins with this state: its upper half is the Trainer ID.
XdEevee xd_new_game(uint32_t seed);

//  "Hardy" to "Quirky", in the order of the games.
const std::array<std::string, 25>& xd_nature_names();

//  The nature in a text of the summary, such as "QUIET nature.": 0 to 24, or -1.
int xd_read_nature(const std::string& text);


//  What was read on the screen. Anything but the ID may be missing.
struct XdEeveeSeen{
    int trainer_id = -1;
    int nature = -1;
    std::optional<bool> male;
    XdStats stats{{-1, -1, -1, -1, -1, -1}};

    std::string to_str() const;
};

//  All the states that give this Eevee.
std::vector<uint32_t> xd_new_games_like(const XdEeveeSeen& seen);


class XdEeveeHunt{
public:
    //  "nature": 0 to 24, or -1 for any. No try waits longer than "max_wait"
    //  seconds. Without a nature, one that comes in the first twenty minutes is
    //  tried again before a later one is.
    XdEeveeHunt(int nature, double max_wait);

    struct Plan{
        //  Seconds between the loading of the suspend point and the A that
        //  confirms the name.
        double wait = 0;
        //  The Eevee this wait is for. Without one, the try is there to learn
        //  where the generator is.
        std::optional<XdEevee> target;
        //  There is no such Eevee within the longest wait.
        bool out_of_reach = false;
    };
    Plan next();

    enum class Outcome{
        SHINY,
        //  It fits with the tries before it, "steps_off" steps away from the
        //  target.
        FITS,
        //  Not known yet where the generator is.
        LEARNING,
        //  No Eevee looks like this: something was read wrong. The try does
        //  not count.
        IMPOSSIBLE,
        //  It does not fit with the tries before it: something was read
        //  wrong, or they were. After a few of these in a row the older tries
        //  are forgotten (STARTED_AGAIN).
        DOES_NOT_FIT,
        STARTED_AGAIN,
        //  A longer wait makes no difference: the European version of the
        //  game, in which the generator stands still on that screen.
        STANDS_STILL,
    };
    struct Result{
        Outcome outcome = Outcome::LEARNING;
        std::optional<int64_t> steps_off;
        //  When there is only one that fits.
        std::optional<XdEevee> eevee;
        //  SHINY, but one of the things on the summary was read differently:
        //  the rest is exactly the target.
        bool read_differently = false;
    };
    //  The try with this wait gave this Eevee.
    Result add(double wait, const XdEeveeSeen& seen);

    //  Steps of the generator per second, as far as it is known.
    double steps_per_second() const;

private:
    struct Point{
        double wait;
        int64_t steps;      //  From the first try.
    };
    //  One explanation of what was seen: where the generator was in the first
    //  try, and how far from there in the others.
    struct Track{
        uint32_t base;
        std::vector<Point> points;
    };
    static double speed_of(const std::vector<Point>& points);
    static double steps_at(const std::vector<Point>& points, double wait);
    static int64_t steps_at_once(const std::vector<Point>& points);
    static bool stands_still(const std::vector<Point>& points);
    static double crookedness(const std::vector<Point>& points);
    static void keep_straightest(std::vector<Track>& tracks);

    //  Is there a shiny one to wait for, at most this long? "missed": there is
    //  one, but it was missed too often.
    bool find_target(Plan& plan, double max_wait, int64_t at_once, bool& missed);

    Result add_seen(double wait, const XdEeveeSeen& seen);
    bool is_target(const XdEeveeSeen& seen) const;

    int m_nature;
    double m_max_wait;
    double m_usual_wait;
    std::vector<Track> m_tracks;
    int m_misfits = 0;
    std::optional<int64_t> m_target_steps;
    std::optional<XdEevee> m_target;
    //  How many tries for each target went as they should, and missed it.
    std::map<int64_t, int> m_missed;
};


void add_tests_PokemonXdEevee(UnitTestDatabase& database);



}
}
#endif
