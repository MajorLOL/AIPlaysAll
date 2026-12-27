/*  AIPlaysAll Pokemon Ruby and Sapphire: the Jirachi of the bonus disc
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The American bonus disc of Pokemon Colosseum gives a Jirachi (WISHMKR, ID
 *  20043) to a save of Pokemon Ruby or Sapphire. The disc makes it from one
 *  number: the checksum of the first part of that save, with the trainer, the
 *  options, the Pokedex and the play time in it. So there are 65536 of them,
 *  nine are shiny, and which one comes is decided when the game is saved: a
 *  save on the right frame of the play time gives the one that is wanted.
 *
 *  Here is the calculation: the part of the save, its checksum, the Jirachi of
 *  a checksum, and on which play times a shiny one comes. PlayClock finds the
 *  play time to the frame from what the save window shows (hours and minutes),
 *  by opening it again and again around the change of a minute. No controller
 *  and no video in this file.
 *
 *  How the save is built, and how many frames there are between the last A and
 *  the save, was read in the source of the game (pret/pokeruby). The whole was
 *  checked with a save of which the checksum and the Jirachi are known: see
 *  add_tests_PokemonWishmaker().
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonWishmaker_H
#define PokemonAutomation_AIPlaysAll_PokemonWishmaker_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_PokemonXdEevee.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  ---- The Jirachi

struct WishmakerJirachi{
    uint16_t checksum = 0;
    uint32_t pid = 0;
    int nature = 0;         //  0 to 24, see xd_nature_names().
    XdStats ivs{};          //  HP, Attack, Defense, Sp. Atk, Sp. Def, Speed.
    XdStats stats{};        //  At level 5.
    bool ganlon = false;    //  It holds a Ganlon Berry, or else a Salac Berry.
    bool shiny = false;

    std::string to_str() const;
};
WishmakerJirachi wishmaker_jirachi(uint16_t checksum);

//  The nine checksums that give a shiny one.
const std::array<uint16_t, 9>& wishmaker_shiny_checksums();


//  ---- The save

//  The play time, as one number: 60 frames in a second.
constexpr int64_t PLAY_FRAMES_PER_MINUTE = 60 * 60;
constexpr int64_t PLAY_FRAMES_PER_HOUR = 60 * PLAY_FRAMES_PER_MINUTE;
//  "0:10:38 and 24 frames"
std::string play_time_text(int64_t frames);
//  "0:10:38.24": hours, minutes, seconds, frames. -1: not a play time.
int64_t read_play_time(const std::string& text);

//  Everything in this part of the save that a player can choose. It is for a
//  game that began with an empty battery: its clock stands still.
struct WishmakerSave{
    std::string name = "";
    bool girl = false;
    uint16_t trainer_id = 0;
    uint16_t secret_id = 0;
    //  What the clock in the bedroom was set to.
    int clock_hour = 10;
    int clock_minute = 0;
    //  0: Treecko, 1: Torchic, 2: Mudkip.
    int starter = 0;
    //  What was seen besides the starters and Poochyena (National Pokedex).
    std::vector<int> also_seen;

    int text_speed = 2;     //  0: SLOW, 1: MID, 2: FAST.
    bool scene = true;
    bool set_style = false;
    bool stereo = false;
    int buttons = 0;        //  0: NORMAL, 1: LR, 2: L=A.
    int frame = 1;          //  1 to 20.
};

constexpr size_t WISHMAKER_BLOCK_SIZE = 0x890;
using WishmakerBlock = std::array<uint8_t, WISHMAKER_BLOCK_SIZE>;

//  False: a letter in the name that the game does not have, or no name.
bool wishmaker_block(const WishmakerSave& save, WishmakerBlock& block);
void set_play_time(WishmakerBlock& block, int64_t frames);
int64_t get_play_time(const WishmakerBlock& block);
uint16_t wishmaker_checksum(const WishmakerBlock& block);

//  From a file of the whole save (128 KB, from a cartridge reader): the part of
//  the newest save. False (with "error") when it is no save of these games.
bool read_wishmaker_block(const std::vector<uint8_t>& file, WishmakerBlock& block, std::string& error);

//  Ruby and Sapphire with an empty battery begin with the same random numbers
//  every time, and the Secret ID is the number before the Trainer ID. So the
//  Trainer ID tells it. More than one: the likely one is first.
std::vector<uint16_t> wishmaker_secret_ids(uint16_t trainer_id);


//  ---- When to save

struct WishmakerMoment{
    int64_t frames = 0;     //  The play time in the save.
    WishmakerJirachi jirachi;
};
//  Every shiny Jirachi (or only the one with this nature, 0 to 24) for a save
//  from this play time on, up to the other one.
std::vector<WishmakerMoment> wishmaker_moments(
    const WishmakerBlock& block, int nature, int64_t from, int64_t to
);

//  The same with other options in the game: the first moment for each set of
//  options that has one before the first moment of the options as they are.
struct WishmakerOptions{
    bool scene = true;
    bool set_style = false;
    bool stereo = false;
    int frame = 1;
    WishmakerMoment moment;

    std::string to_str() const;
};
std::vector<WishmakerOptions> wishmaker_other_options(
    const WishmakerBlock& block, int nature, int64_t from, int64_t to
);

//  What the summary says of the Jirachi that came. -1: not known.
struct WishmakerSeen{
    int nature = -1;
    XdStats stats{{-1, -1, -1, -1, -1, -1}};
    std::optional<bool> ganlon;
};
//  It was planned to save on this play time, and this came. How many frames too
//  late (or too early, below zero) the save was: all that fit, up to "most", the
//  smallest first.
std::vector<int64_t> wishmaker_frames_off(
    const WishmakerBlock& block, int64_t planned, const WishmakerSeen& seen, int64_t most
);


//  ---- The play time, to the frame

//  Frames of a Game Boy Advance in a second.
constexpr double GBA_FPS = 16777216. / 280896.;

//  Between the A on SAVE and the frame on which the save window reads the play
//  time, and between the last A ("Is it okay to overwrite it?") and the save. With
//  the text speed FAST.
constexpr int64_t SAVE_WINDOW_FRAMES = 3;
constexpr int64_t SAVE_FRAMES = 38;

//  The save window shows hours and minutes. Opened a moment before the minute
//  changes it shows the old one, a moment later the new one: a few of those tell
//  the play time to the frame. A press can come a frame early or late, so it does
//  not trust one of them completely.
class PlayClock{
public:
    PlayClock();

    //  A was pressed on SAVE at this time (seconds, any clock), and the window
    //  showed this many minutes (hours * 60 + minutes). False: that does not fit
    //  at all with the ones before it, and is not used.
    bool add(double when, int64_t minutes);

    //  When to press for the next one, not before "earliest".
    double next(double earliest) const;

    //  How sure it is: half of the time the error is less than this, in frames.
    double error_frames() const;
    bool ready() const;
    size_t looks() const{ return m_looks; }

    //  When to press A on the last question, so that this play time is saved.
    double press_for(int64_t frames) const;
    //  The play time at this time.
    int64_t play_time(double when) const;

private:
    //  The time on which the window would have shown 0:00 for the first time.
    double quantile(double part) const;
    double middle() const{ return quantile(0.5); }

    size_t m_looks = 0;
    double m_first = 0;         //  The place of the first cell.
    double m_last_look = 0;
    std::vector<double> m_cells;
};


void add_tests_PokemonWishmaker(UnitTestDatabase& database);



}
}
#endif
