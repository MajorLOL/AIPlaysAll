/*  Pokemon RSE Reset Wait
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  How long a hunt waits after a soft reset before it goes on.
 *
 *  Ruby and Sapphire take their first random number from the clock of the
 *  cartridge, so a short random wait is enough. Without a working clock (a dry
 *  battery, or a copy without one), and always in Emerald, every reset replays
 *  the same random numbers. A random wait of 0 to 5 seconds then keeps trying
 *  the same 300 places in them, and only 1 in 28 games has a shiny there. So
 *  each try waits one frame longer than the one before it: a new place each
 *  time, the nearest ones first.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_ResetWait_H
#define PokemonAutomation_PokemonRSE_ResetWait_H

#include "Common/Cpp/Time.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/Options/BatchOption.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


//  One hour. After that from the start again: the timing of the buttons is not
//  the same to the frame, so a first round misses about a third.
const uint32_t MAX_RESET_WAIT_FRAMES = 215000;

//  This many frames of the GBA: 59.7275 per second.
Milliseconds gba_frames(uint32_t frames);


class ResetWaitOption : public BatchOption{
public:
    //  "emerald": the program is also for Emerald, so its option names that game.
    //  "ticked": as the program comes, it is ticked: one that starts with Emerald chosen.
    explicit ResetWaitOption(bool emerald, bool ticked = false);

    //  The wait for the try that comes now, once per reset. "dry_battery": the
    //  game has just said that its battery is dry.
    Milliseconds next(Logger& logger, bool dry_battery);

public:
    BooleanCheckBoxOption SAME_NUMBERS;
    //  Set by next() and saved at once, so that a later run goes on where this one stopped, also after a crash.
    SimpleIntegerOption<uint32_t> FRAMES;
};


}
}
}
#endif
