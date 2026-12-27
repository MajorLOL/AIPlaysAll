/*  PokemonLZA - Search for a species that was not caught yet
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  When to believe a name plate, and when to go on. The hooks keep it apart
 *  from the console, so that it also runs in a made-up game.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_NewSpeciesSearch_H
#define PokemonAutomation_PokemonLZA_NewSpeciesSearch_H

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_LockTargetPlate.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


enum class TargetVerdict{
    CAUGHT,
    NOT_CAUGHT,
    UNSURE,
};

//  What one lock showed, look after look.
class PlateLooks{
public:
    //  `moves`: the moves show what they do to the target, so there is one.
    void add(PlateReading reading, bool moves);

    //  "Not caught" only when every plate of this lock said so, and enough did.
    TargetVerdict verdict() const;

private:
    size_t m_caught = 0;
    size_t m_not_caught = 0;
    size_t m_unsure = 0;
    bool m_moves = false;
};


struct SearchTarget{
    TargetVerdict verdict = TargetVerdict::UNSURE;
    //  The plate's place on the screen.
    double x = 0;
    double y = 0;
};

enum class SpotRefresh{
    DONE,
    FAILED,         //  Another try may work, as after wild Pokemon let go.
    OUT_OF_CALORIES,
};

struct SearchProgress{
    size_t refreshes = 0;
    size_t caught = 0;      //  Targets of species that were caught before.
    size_t unsure = 0;
    size_t empty = 0;       //  Spots with nothing to lock on to.
};

enum class SearchEnd{
    FOUND,
    REFRESHES_DONE,
    OUT_OF_CALORIES,
    NOTHING_HERE,       //  Nothing to lock on to, many times in a row.
    CANNOT_REFRESH,
};

struct SearchHooks{
    //  Locks on to a Pokemon around the player and looks at it; none when
    //  there is nothing.
    std::function<std::optional<SearchTarget>()> lock_on;
    //  The next target to the right, with the lock held; none when it is gone.
    std::function<std::optional<SearchTarget>()> next;
    //  Other Pokemon around the player.
    std::function<SpotRefresh()> refresh;
    //  Called after everything that changes the progress. Optional.
    std::function<void(const SearchProgress& progress)> on_progress = nullptr;
};

struct SearchLimits{
    size_t refreshes = 0;   //  0: no limit
};

//  Looks and refreshes until something was seen twice, with a new lock in
//  between, that is not caught yet.
SearchEnd search_new_species(const SearchHooks& hooks, const SearchLimits& limits);


//  Two low readings in a row: one alone may be misread.
class CalorieGuard{
public:
    explicit CalorieGuard(uint16_t least) : m_least(least) {}

    //  None: it did not read. True when it is time to stop.
    bool add(std::optional<uint16_t> calories);

private:
    uint16_t m_least;
    size_t m_low = 0;
    size_t m_unread = 0;
};



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
