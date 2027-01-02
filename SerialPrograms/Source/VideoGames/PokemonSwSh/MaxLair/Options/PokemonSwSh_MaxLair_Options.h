/*  Max Lair Options
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_MaxLair_Options_H
#define PokemonAutomation_PokemonSwSh_MaxLair_Options_H

#include <chrono>
#include <set>
#include <string>
#include <vector>
#include "Common/Compiler.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "VideoGames/PokemonSwSh/MaxLair/Framework/PokemonSwSh_MaxLair_Stats.h"
#include "VideoGames/PokemonSwSh/Options/PokemonSwSh_DateToucher.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
namespace MaxLairInternal{


extern const std::string MODULE_NAME;
extern const std::chrono::milliseconds INFERENCE_RATE;




class HostingSwitch : public IntegerEnumDropdownOption{
public:
    HostingSwitch();
    using ConfigOption::check_validity;
    std::string check_validity(size_t consoles) const;
};



class BossSlotOption : public IntegerEnumDropdownOption{
public:
    BossSlotOption();
};


class MaxLairTouchDateIntervalOption : public PokemonSwSh::TouchDateIntervalOption{
public:
    MaxLairTouchDateIntervalOption();
};




enum class CaughtScreenAction{
    STOP_PROGRAM,
    TAKE_NON_BOSS_SHINY_AND_CONTINUE,
    RESET,
};
class EndBattleDecider{
public:
    virtual std::string normal_ball(
        size_t console_index
    ) const = 0;

    //  AIPlaysAll: The ball for this Pokemon that is not the boss. Empty if the
    //  player has not chosen one. "opponent" is every Pokemon that it can be.
    virtual std::string pokemon_ball(const std::set<std::string>& opponent) const = 0;

    //  AIPlaysAll: Whether to throw a ball at all. "caught" is what this adventure
    //  has already caught, as in GlobalState.
    virtual bool wants_to_catch(
        const std::vector<std::set<std::string>>& caught,
        const std::set<std::string>& opponent, bool boss
    ) const{
        return true;
    }

    virtual std::string boss_ball(
        size_t console_index, const std::string& boss_slug
    ) const = 0;
    virtual CaughtScreenAction end_adventure_action(
        size_t console_index, const std::string& boss_slug,
        const PathStats& path_stats,
        bool any_shiny, bool boss_is_shiny
    ) const = 0;
    
    // For BossFinder: whether the boss is in the "save on the go" list.
    virtual bool is_in_save_list(const std::string& boss_slug) const { return false; }
};








}
}
}
}
#endif
