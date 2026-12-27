/*  Max Lair Options (Ball per Pokemon)
 *
 *  AIPlaysAll: a ball for some Pokemon that are not the boss.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_MaxLair_Options_BallTable_H
#define PokemonAutomation_PokemonSwSh_MaxLair_Options_BallTable_H

#include <set>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Options/EditableTableOption.h"
#include "CommonTools/Options/StringSelectOption.h"
#include "VideoGames/PokemonSwSh/Options/PokemonSwSh_BallSelectOption.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonSwSh{
namespace MaxLairInternal{


//  "table" is {name of the Pokemon, ball}.
//  "opponent" is every Pokemon that the opponent can be. (Max Lair slugs)
//
//  Returns the ball for this opponent. The first row that fits wins.
//  Returns an empty string if the table has none, or if it isn't sure which
//  Pokemon this is and that makes a difference.
std::string find_ball_for_opponent(
    const std::vector<std::pair<std::string, std::string>>& table,
    const std::set<std::string>& opponent
);


class PokemonBallRow : public EditableTableRow{
public:
    PokemonBallRow(EditableTableOption& parent_table);
    virtual std::unique_ptr<EditableTableRow> clone() const override;

public:
    StringSelectCell pokemon;
    PokemonBallSelectCell ball;
};


class PokemonBallTable : public EditableTableOption_t<PokemonBallRow>{
public:
    PokemonBallTable();

    std::string find_ball(const std::set<std::string>& opponent) const;

    virtual std::vector<std::string> make_header() const override;
};


void add_tests_MaxLairBallTable(UnitTestDatabase& database);



}
}
}
}
#endif
