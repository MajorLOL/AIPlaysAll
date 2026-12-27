/*  PokemonLZA - Search for a species that was not caught yet
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include "VideoGames/PokemonLZA/Programs/AutoStory/Actions/PokemonLZA_AutoStoryCatchPlan.h"
#include "PokemonLZA_NewSpeciesSearch.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


namespace{

constexpr size_t LEAST_LOOKS = 4;
constexpr size_t MOST_TARGETS = 4;
//  Locks at one spot when something may be new, and how many have to say so.
constexpr size_t LOCKS_TO_CHECK = 3;
constexpr size_t LOCKS_TO_BELIEVE = 2;
constexpr size_t MOST_EMPTY_SPOTS = 12;
constexpr size_t MOST_FAILED_REFRESHES = 5;
constexpr size_t LOW_READINGS = 2;
constexpr size_t MOST_UNREAD = 5;


struct SpotLook{
    size_t caught = 0;
    size_t not_caught = 0;
    size_t unsure = 0;

    bool empty() const{
        return caught + not_caught + unsure == 0;
    }
};

//  Stops at the first that is not caught, with the lock on it.
SpotLook look_around(const SearchHooks& hooks){
    SpotLook spot;
    LockTargetCycle cycle(MOST_TARGETS);
    std::optional<SearchTarget> target = hooks.lock_on();
    while (target){
        LockTarget seen;
        seen.x = target->x;
        seen.y = target->y;
        const size_t before = cycle.targets().size();
        const bool more = cycle.add(seen);
        if (cycle.targets().size() == before){
            break;      //  Round.
        }
        switch (target->verdict){
        case TargetVerdict::CAUGHT:
            spot.caught++;
            break;
        case TargetVerdict::UNSURE:
            spot.unsure++;
            break;
        case TargetVerdict::NOT_CAUGHT:
            spot.not_caught++;
            return spot;
        }
        if (!more){
            break;
        }
        target = hooks.next();
    }
    return spot;
}

} // namespace


void PlateLooks::add(PlateReading reading, bool moves){
    m_moves = m_moves || moves;
    switch (reading){
    case PlateReading::NO_PLATE:
        return;
    case PlateReading::CAUGHT:
        m_caught++;
        return;
    case PlateReading::NOT_CAUGHT:
        m_not_caught++;
        return;
    case PlateReading::UNSURE:
        m_unsure++;
        return;
    }
}

TargetVerdict PlateLooks::verdict() const{
    if (m_caught > m_not_caught){
        return TargetVerdict::CAUGHT;
    }
    if (m_moves && m_not_caught >= LEAST_LOOKS && m_caught == 0 && m_unsure == 0){
        return TargetVerdict::NOT_CAUGHT;
    }
    return TargetVerdict::UNSURE;
}


bool CalorieGuard::add(std::optional<uint16_t> calories){
    if (!calories){
        m_unread++;
        return m_unread >= MOST_UNREAD;
    }
    m_unread = 0;
    m_low = *calories <= m_least ? m_low + 1 : 0;
    return m_low >= LOW_READINGS;
}


SearchEnd search_new_species(const SearchHooks& hooks, const SearchLimits& limits){
    SearchProgress progress;
    const auto changed = [&]{
        if (hooks.on_progress){
            hooks.on_progress(progress);
        }
    };

    size_t empty_in_a_row = 0;
    while (true){
        const SpotLook spot = look_around(hooks);
        progress.caught += spot.caught;
        if (spot.empty()){
            progress.empty++;
            empty_in_a_row++;
        }else{
            empty_in_a_row = 0;
        }

        //  A plate that was half hidden reads as not caught too: only one that
        //  says so again after a new lock counts.
        const bool doubt = spot.not_caught != 0 || spot.unsure != 0;
        size_t says_new = spot.not_caught;
        for (size_t lock = 1; doubt && lock < LOCKS_TO_CHECK && says_new < LOCKS_TO_BELIEVE; lock++){
            says_new += look_around(hooks).not_caught;
        }
        if (says_new >= LOCKS_TO_BELIEVE){
            changed();
            return SearchEnd::FOUND;
        }
        progress.unsure += doubt;
        changed();

        if (empty_in_a_row >= MOST_EMPTY_SPOTS){
            return SearchEnd::NOTHING_HERE;
        }
        if (limits.refreshes != 0 && progress.refreshes >= limits.refreshes){
            return SearchEnd::REFRESHES_DONE;
        }

        size_t failed = 0;
        while (true){
            const SpotRefresh refreshed = hooks.refresh();
            if (refreshed == SpotRefresh::DONE){
                break;
            }
            if (refreshed == SpotRefresh::OUT_OF_CALORIES){
                return SearchEnd::OUT_OF_CALORIES;
            }
            failed++;
            if (failed >= MOST_FAILED_REFRESHES){
                return SearchEnd::CANNOT_REFRESH;
            }
        }
        progress.refreshes++;
        changed();
    }
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
