/*  Strength Sap
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Checks the Attack of a wild Pokemon with Strength Sap on the first turn. See
 *  PokemonSV_AttackCheck.h for how that works.
 *
 */

#ifndef PokemonAutomation_PokemonSV_StrengthSap_H
#define PokemonAutomation_PokemonSV_StrengthSap_H

#include <stdint.h>
#include <optional>
#include <string>
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/Options/Pokemon_StatsHuntFilter.h"
#include "VideoGames/PokemonSV/Options/PokemonSV_BattleMoveTable.h"
#include "PokemonSV_AttackCheck.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


class StrengthSapOption : public GroupOption, private ConfigOption::Listener{
public:
    ~StrengthSapOption();
    StrengthSapOption();

    //  What the stop conditions say about the Attack of the target.
    AttackCheck make_check(const Pokemon::StatsHuntIvJudgeFilterTable& stop_conditions) const;

    //  Throws a UserSetupError if the check can never skip a catch.
    void check_settings(Logger& logger, const Pokemon::StatsHuntIvJudgeFilterTable& stop_conditions) const;

    //  0 for the first move.
    uint8_t move_slot() const;

private:
    virtual void on_config_value_changed(void* object) override;

    StaticTextOption DESCRIPTION;
    EnumDropdownOption<BattleMoveType> MOVE;
    IntegerEnumDropdownOption TARGET;
    SimpleIntegerOption<uint8_t> BASE_ATTACK;
    SimpleIntegerOption<uint8_t> LEVEL;
};


//  Call this on the first turn, in the battle menu. It uses the move in this slot and returns as
//  soon as the HP bar tells enough, or at the end of the turn.
//
//  Throws a UserSetupError if too little HP is missing.
struct StrengthSapResult{
    //  False if the battle is still in its first turn.
    bool turn_used = false;

    //  Nothing if the HP could not be read, or if it did not go up.
    std::optional<AttackCheck::Verdict> verdict;
};
StrengthSapResult use_strength_sap(
    VideoStream& stream, ProControllerContext& context,
    const AttackCheck& check, uint8_t move_slot
);


}
}
}
#endif
