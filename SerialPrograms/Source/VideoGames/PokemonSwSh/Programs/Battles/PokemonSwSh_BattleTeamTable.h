/*  PokemonSwSh Battles: how the own Pokemon fight
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_BattleTeamTable_H
#define PokemonAutomation_PokemonSwSh_BattleTeamTable_H

#include <string>
#include <vector>
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTableOption.h"
#include "CommonFramework/Options/LabelCellOption.h"
#include "PokemonSwSh_BattleRunner.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


enum class BattleMoveChoice{
    NONE,
    MOVE_1,
    MOVE_2,
    MOVE_3,
    MOVE_4,
};

class BattleTeamRow : public StaticTableRow{
public:
    //  "index": 0 for the Pokemon that starts.
    BattleTeamRow(size_t index);

    BattlePokemonPlan plan() const;

    LabelCellOption POKEMON;
    EnumDropdownCell<BattleMoveChoice> OPENING;
    SimpleIntegerCell<uint8_t> OPENING_TIMES;
    EnumDropdownCell<BattleMoveChoice> ATTACK_1;
    EnumDropdownCell<BattleMoveChoice> ATTACK_2;
    EnumDropdownCell<BattleMoveChoice> ATTACK_3;
    EnumDropdownCell<BattleMoveChoice> ATTACK_4;
    EnumDropdownCell<BattleDynamax> DYNAMAX;
};

class BattleTeamTable : public StaticTableOption{
public:
    BattleTeamTable(std::string label, size_t rows);

    virtual std::vector<std::string> make_header() const override;

    //  The first "count" rows.
    std::vector<BattlePokemonPlan> team(size_t count) const;
};



}
}
}
#endif
