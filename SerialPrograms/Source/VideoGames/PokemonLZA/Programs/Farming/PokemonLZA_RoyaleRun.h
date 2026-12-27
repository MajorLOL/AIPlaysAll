/*  PokemonLZA - Royale run
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Nights in the Battle Zones of the Z-A Royale, by the pilot of Follow the
 *  Story. It walks, battles and heals; this decides when it is enough. The
 *  hooks keep it apart from the console, so that it also runs in a made-up
 *  game.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_RoyaleRun_H
#define PokemonAutomation_PokemonLZA_RoyaleRun_H

#include <cstddef>
#include <functional>
#include <string>
#include "Pokemon/AutoStory/Pokemon_StoryFailure.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryTypes.h"
#include "VideoGames/PokemonLZA/Programs/Pilot/PokemonLZA_StoryPilot.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


struct RoyaleLimits{
    size_t nights = 0;      //  0: no limit
    size_t battles = 0;     //  0: no limit
    //  Loads of the save in a row, without a battle in between.
    size_t reloads = 1;
};

struct RoyaleProgress{
    size_t nights = 0;
    size_t battles = 0;
    size_t losses = 0;
    size_t heals = 0;
    size_t reloads = 0;
};

enum class RoyaleEnd{
    NIGHTS_DONE,
    BATTLES_DONE,
    NO_BATTLES,     //  Two nights in a row without one.
    NO_NIGHT,       //  The story does not let the night come.
    LOSING,         //  Too many battles lost in a row.
    NOT_RUNNING,    //  The HOME menu of the Switch shows.
    STUCK,          //  `failure` tells where.
};

struct RoyaleResult{
    RoyaleEnd end = RoyaleEnd::STUCK;
    RoyaleProgress done;
    //  With STUCK and NOT_RUNNING.
    Pokemon::StoryFailure failure = {};
};

struct RoyaleHooks{
    PilotHooks pilot;
    //  By day: passes the time until the night, as on a bench. False when it
    //  did not work. Optional: without it the pilot waits.
    std::function<bool()> pass_day = nullptr;
    //  Loads the latest save; false when that did not work. Optional.
    std::function<bool(const Pokemon::StoryFailure& failure)> reload = nullptr;
    //  Called after everything that changes the progress. Optional.
    std::function<void(const RoyaleProgress& progress)> on_progress = nullptr;
};


//  Plays until a limit is reached or it cannot go on. The player stands free
//  on the overworld when a limit ends it.
RoyaleResult run_royale(PlzaBackend& backend, const RoyaleHooks& hooks, const RoyaleLimits& limits);



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
