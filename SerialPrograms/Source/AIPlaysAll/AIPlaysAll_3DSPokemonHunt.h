/*  AIPlaysAll Pokémon on the Nintendo 3DS: the hunts themselves
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Two hunts, on any way to a 3DS that can press its buttons and show its
 *  screens (Handheld):
 *
 *    - Gifts: reset the game, take the Pokémon, open its summary, compare it
 *      with the normal ones (AIPlaysAll_3DSPokemonEyes.h), and again.
 *    - Eggs (X and Y): ride next to the Day Care until the man has an egg,
 *      take it, and again until the party has enough of them; ride until they
 *      have hatched, and compare each summary. Without a shiny the game is
 *      reset, so the party never fills up and every round starts on the same
 *      place.
 *
 *  The rule of both: the game is reset only after a clear "like the normal
 *  ones" for every Pokémon that was received or hatched. Anything else (another
 *  colour, a mark, a screen that is not the summary, no picture) stops the
 *  hunt with the Pokémon still there.
 *
 *  The way through the game's menus and conversations is a line of buttons that
 *  the user can change ("X, A, RIGHT, A, A"), as nobody has tried them on a
 *  3DS yet; the first run saves a picture after every button.
 *
 *  No console and no clock in here: the tests play both hunts on a pretended
 *  3DS (AIPlaysAll_3DSPokemonTest.cpp).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_3DSPokemonHunt_H
#define PokemonAutomation_AIPlaysAll_3DSPokemonHunt_H

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>
#include <QImage>
#include "Common/Cpp/Color.h"
#include "AIPlaysAll_3DS.h"
#include "AIPlaysAll_3DSPokemonEyes.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ThreeDS{
namespace Hunts{


//
//  The 3DS
//

//  The newest picture of each screen, the right way up.
struct Shot{
    QImage top;         //  400 x 240
    QImage bottom;      //  320 x 240
    //  When each came, on the clock of now_ms(); -1: none yet.
    int64_t top_ms = -1;
    int64_t bottom_ms = -1;
};

//  A 3DS: its buttons and its two screens, whatever the way to it.
class Handheld{
public:
    virtual ~Handheld() = default;

    //  Holds "state" for "ms" and keeps holding it: the next keep() goes on
    //  without a gap, release() lets go. Throws when the program is stopped.
    virtual void keep(const PadState& state, int ms) = 0;
    virtual void release() = 0;
    //  The game is going to be reset (Stream::rest()).
    virtual void before_reset(){}
    virtual void wait(int ms) = 0;
    virtual int64_t now_ms() const = 0;
    virtual Shot latest() = 0;
    //  What is known about why no picture comes. Empty: nothing.
    virtual std::string trouble() const = 0;
};


//
//  The buttons as text
//

//  One press.
struct KeyStep{
    PadState state;         //  nothing held: only a wait
    int hold_ms = 100;
    //  As it was typed, for the log and the name of its picture.
    std::string name;
};

//  "X, A, RIGHT*2, A+B, LEFT:2000, WAIT:1500, TOUCH:160/120, C-LEFT:3000":
//  buttons (HOME is not one of them), *2 presses it twice, :2000 holds it
//  that many ms, C- is the circle pad. Returns what is wrong; empty: nothing.
std::string parse_keys(const std::string& text, std::vector<KeyStep>& steps);


//
//  The gifts
//

enum class GiftGame{ XY, USUM };

struct GiftInfo{
    const char* code;           //  kept in the settings and in the folder's name
    GiftGame game;
    const char* name;
    //  The game gives everybody the same one: only its sex can differ, so
    //  many of them in a row look the same.
    bool always_the_same;
};
//  The gifts that can be shiny.
const std::vector<GiftInfo>& gifts();
std::vector<const GiftInfo*> gifts_of(GiftGame game);
//  Where to stand and save for each of them.
const char* gift_places(GiftGame game);


//
//  What the hunts decide
//

//  Riding with the button held: does the picture still move? When it stops,
//  the game wants something ("Oh?": an egg hatches), and B goes through it.
class RideWatch{
public:
    enum class Action{ RIDE, PRESS_B, STUCK };

    //  A top screen that changes less than this between two looks stands still.
    static constexpr double MOVING = 0.08;
    static constexpr int64_t STILL_MS = 3000;
    //  Moving this long again without standing still: the stop is over. (An
    //  egg that hatches is a moving picture as well, for a shorter time.)
    static constexpr int64_t OVER_MS = 20000;
    //  Pressing B this long while the picture stands still: something else.
    static constexpr int64_t STUCK_MS = 90000;

    //  "moved": thumb_difference() of the top screen and the look before.
    Action next(int64_t now_ms, double moved);

    //  How many stops are over.
    uint32_t stops() const{ return m_stops; }
    bool in_stop() const{ return m_stop_since >= 0; }
    //  One is over, or has begun.
    bool stopped() const{ return m_stops > 0 || m_stop_since >= 0; }

private:
    int64_t m_moving_since = -1;    //  -1: it stands still
    int64_t m_still_since = -1;
    int64_t m_stop_since = -1;      //  -1: not in a stop
    int64_t m_stuck_since = -1;
    uint32_t m_stops = 0;
};

//  How much the party's screen changed, 0 to 1. (The small pictures of the
//  Pokémon move: the smallest difference of all pairs counts.) One place is a
//  sixth of the screen. Rather too low than too high: an egg too many that is
//  counted costs a look, one that is missed would not be looked at.
constexpr double PARTY_GREW = 0.03;
double party_change(const std::vector<QImage>& before, const std::vector<QImage>& now);

//  The keys from the first Pokémon of the party to "slot" (1 to 6; two
//  columns), and into its summary.
std::string keys_to_summary(int slot);


//
//  The hunts
//

enum class HuntCount{ RESET, NORMAL, EGG, HATCHED, SHINY };

//  Where the hunt writes.
class HuntHost{
public:
    virtual ~HuntHost() = default;
    virtual void log(const std::string& text, Color color) = 0;
    virtual void count(HuntCount what) = 0;
    //  Saves a picture; returns its place, empty when it was not saved.
    virtual std::string save(const QImage& picture, const std::string& name) = 0;
    //  A summary that counts as normal: keep it for the next time.
    //  "by_person": a person said so, else the program found it so.
    virtual void keep_normal(const SummaryPictures& pictures, bool by_person) = 0;
};

enum class HuntEnd{
    SHINY,          //  a red mark or other colours
    LOOK,           //  something else is different: a person has to look
    FIRST,          //  the first one: a person has to say that it is a normal one
    FINISHED,       //  as many as were asked for, no shiny
    TROUBLE,        //  an error
};

struct HuntResult{
    HuntEnd end = HuntEnd::TROUBLE;
    std::string text;
    QImage picture;                 //  both screens
    SummaryPictures summary;        //  the one that has to be looked at
};

struct HuntTiming{
    int press_gap_ms = 900;         //  after each press
    int title_ms = 12000;           //  from the reset to the title
    int summary_ms = 2500;          //  until the summary is open
    //  The pictures of one summary.
    int looks = 6;
    int look_every_ms = 500;
};

struct GiftHunt{
    HuntTiming timing;
    std::vector<KeyStep> to_world;      //  from the title to standing in the world
    std::vector<KeyStep> take;          //  the conversation, until the Pokémon is there and the player can walk
    std::vector<KeyStep> to_summary;
    uint32_t resets = 0;                //  0: no limit
    //  This many summaries in a row without another digit: not a new Pokémon.
    uint32_t alike = 6;
    //  The summary that is on the screen at the start is a normal one.
    bool this_one_is_normal = false;
    //  Save a picture after every button (always done for the first one).
    bool save_every_step = false;
};

//  "asked": the summary at which it stopped the last time, without an answer.
HuntResult run_gift_hunt(
    Handheld& handheld, HuntHost& host, NormalSummaries& normal, const GiftHunt& hunt, const SummaryPictures& asked
);


struct EggHunt{
    HuntTiming timing;
    std::vector<KeyStep> to_world;
    std::vector<KeyStep> lap;           //  a ride that ends near the man
    std::vector<KeyStep> ask;           //  the man, whether he has an egg or not
    std::vector<KeyStep> to_party;
    std::vector<KeyStep> to_ride;       //  once, to where it rides until they hatch
    std::vector<KeyStep> ride;          //  again and again
    int eggs = 5;                       //  1 to 5: the places 2 to 6 of the party
    uint32_t laps = 60;                 //  at most, for the eggs of one round
    int hatch_minutes = 30;             //  at most, until all have hatched
    uint32_t rounds = 0;                //  0: no limit
    //  The eggs are in the party already, and the player stands where it can
    //  ride: hatch them, look, and stop. Never resets.
    bool only_hatch = false;
    bool save_every_step = false;
};

HuntResult run_egg_hunt(
    Handheld& handheld, HuntHost& host, NormalSummaries& normal, const EggHunt& hunt, const SummaryPictures& asked
);

//  One summary, the one that is on the screen now.
HuntResult learn_normal(Handheld& handheld, HuntHost& host, NormalSummaries& normal, const HuntTiming& timing);


}
}
}
}
#endif
