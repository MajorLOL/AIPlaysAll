/*  PokemonSwSh Battles: how the own Pokemon fight
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <memory>
#include "Pokemon/Pokemon_Strings.h"
#include "PokemonSwSh_BattleTeamTable.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


namespace{

const EnumDropdownDatabase<BattleMoveChoice>& move_database(){
    static const EnumDropdownDatabase<BattleMoveChoice> database{
        {BattleMoveChoice::NONE,   "none",  "-"},
        {BattleMoveChoice::MOVE_1, "move1", "Move 1"},
        {BattleMoveChoice::MOVE_2, "move2", "Move 2"},
        {BattleMoveChoice::MOVE_3, "move3", "Move 3"},
        {BattleMoveChoice::MOVE_4, "move4", "Move 4"},
    };
    return database;
}

const EnumDropdownDatabase<BattleDynamax>& dynamax_database(){
    static const EnumDropdownDatabase<BattleDynamax> database{
        {BattleDynamax::NEVER,          "never",         "Never"},
        {BattleDynamax::AT_ONCE,        "at-once",       "At once"},
        {BattleDynamax::AFTER_OPENING,  "after-opening", "After the opening move"},
    };
    return database;
}

}   //  namespace


BattleTeamRow::BattleTeamRow(size_t index)
    : StaticTableRow(std::to_string(index + 1))
    , POKEMON(LockMode::LOCK_WHILE_RUNNING, std::to_string(index + 1))
    , OPENING(move_database(), LockMode::LOCK_WHILE_RUNNING, BattleMoveChoice::NONE)
    , OPENING_TIMES(LockMode::LOCK_WHILE_RUNNING, 1, 1, 6)
    , ATTACK_1(move_database(), LockMode::LOCK_WHILE_RUNNING, BattleMoveChoice::MOVE_1)
    , ATTACK_2(move_database(), LockMode::LOCK_WHILE_RUNNING, BattleMoveChoice::MOVE_2)
    , ATTACK_3(move_database(), LockMode::LOCK_WHILE_RUNNING, BattleMoveChoice::MOVE_3)
    , ATTACK_4(move_database(), LockMode::LOCK_WHILE_RUNNING, BattleMoveChoice::MOVE_4)
    , DYNAMAX(dynamax_database(), LockMode::LOCK_WHILE_RUNNING, index == 0 ? BattleDynamax::AT_ONCE : BattleDynamax::NEVER)
{
    PA_ADD_STATIC(POKEMON);
    PA_ADD_OPTION(OPENING);
    PA_ADD_OPTION(OPENING_TIMES);
    PA_ADD_OPTION(ATTACK_1);
    PA_ADD_OPTION(ATTACK_2);
    PA_ADD_OPTION(ATTACK_3);
    PA_ADD_OPTION(ATTACK_4);
    PA_ADD_OPTION(DYNAMAX);
}

BattlePokemonPlan BattleTeamRow::plan() const{
    BattlePokemonPlan ret;
    const BattleMoveChoice opening = OPENING;
    if (opening != BattleMoveChoice::NONE){
        ret.opening = (size_t)opening - 1;
    }
    ret.opening_times = OPENING_TIMES;
    ret.attacks.clear();
    for (const EnumDropdownCell<BattleMoveChoice>* cell : {&ATTACK_1, &ATTACK_2, &ATTACK_3, &ATTACK_4}){
        const BattleMoveChoice attack = *cell;
        if (attack == BattleMoveChoice::NONE){
            continue;
        }
        const size_t move = (size_t)attack - 1;
        if (std::find(ret.attacks.begin(), ret.attacks.end(), move) == ret.attacks.end()){
            ret.attacks.emplace_back(move);
        }
    }
    ret.dynamax = DYNAMAX;
    return ret;
}


BattleTeamTable::BattleTeamTable(std::string label, size_t rows)
    : StaticTableOption(std::move(label), LockMode::LOCK_WHILE_RUNNING)
{
    for (size_t c = 0; c < rows; c++){
        add_row(std::make_unique<BattleTeamRow>(c));
    }
    finish_construction();
}

std::vector<std::string> BattleTeamTable::make_header() const{
    return std::vector<std::string>{
        Pokemon::STRING_POKEMON,
        "Opening Move",
        "Times",
        "1st Attack",
        "2nd Attack",
        "3rd Attack",
        "4th Attack",
        "Dynamax",
    };
}

std::vector<BattlePokemonPlan> BattleTeamTable::team(size_t count) const{
    std::vector<BattlePokemonPlan> ret;
    for (const StaticTableRow* row : table()){
        if (ret.size() < count){
            ret.emplace_back(static_cast<const BattleTeamRow&>(*row).plan());
        }
    }
    return ret;
}



}
}
}
