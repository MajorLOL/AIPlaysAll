/*  Pokemon RSE Reset Wait
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "CommonFramework/PersistentSettings.h"
#include "CommonTools/Random.h"
#include "PokemonRSE_ResetWait.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


Milliseconds gba_frames(uint32_t frames){
    return Milliseconds((uint64_t)frames * 10000000 / 597275);
}


ResetWaitOption::ResetWaitOption(bool emerald, bool ticked)
    : BatchOption(LockMode::LOCK_WHILE_RUNNING)
    , SAME_NUMBERS(
        emerald ?
        "<b>No working clock, or Emerald:</b><br>"
        "Tick this for Emerald, and for a Ruby or Sapphire cartridge with a dry battery or without a clock (many "
        "copies). Every reset then replays the same random numbers, so each try waits one frame longer than the last "
        "one. When the game itself says that its battery is dry, this happens without the tick. With a new battery a "
        "hunt is much faster."
        :
        "<b>No working clock:</b><br>"
        "Tick this for a cartridge with a dry battery or without a clock (many copies). Every reset then replays the "
        "same random numbers, so each try waits one frame longer than the last one. When the game itself says that its "
        "battery is dry, this happens without the tick. With a new battery a hunt is much faster.",
        LockMode::LOCK_WHILE_RUNNING,
        ticked
    )
    , FRAMES(
        "<b>Frames to wait:</b><br>"
        "Only for a game without a working clock: how long the next try waits, 60 frames per second. The program "
        "counts on by itself, also in the next run. Set it to 0 for another Pokémon or another save.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, MAX_RESET_WAIT_FRAMES
    )
{
    PA_ADD_OPTION(SAME_NUMBERS);
    PA_ADD_OPTION(FRAMES);
}

Milliseconds ResetWaitOption::next(Logger& logger, bool dry_battery){
    if (!SAME_NUMBERS && !dry_battery){
        logger.log("Randomly waiting to avoid duplicate hits.");
        return Milliseconds(random_u32(0, 5000));
    }
    const uint32_t frames = FRAMES;
    const Milliseconds wait = gba_frames(frames);
    logger.log(
        "Every reset replays the same random numbers. Waiting " + std::to_string(frames) +
        " frames (" + std::to_string(wait.count() / 1000) + " seconds), one more than the last time."
    );
    FRAMES.set(frames < MAX_RESET_WAIT_FRAMES ? frames + 1 : 0);
    request_panel_settings_save();
    return wait;
}



}
}
}
