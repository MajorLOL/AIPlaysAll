/*  Attack Check
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Strength Sap heals the user by exactly the Attack stat that the target has at that moment. So
 *  the first Strength Sap in a battle tells the Attack stat of a wild Pokemon before it is
 *  caught, and with that its Attack IV for each kind of nature.
 *
 *  This is the part without the game: what the HP bar did, and what that says about the target.
 *
 */

#ifndef PokemonAutomation_PokemonSV_AttackCheck_H
#define PokemonAutomation_PokemonSV_AttackCheck_H

#include <stdint.h>
#include <optional>
#include <set>
#include <string>
#include <vector>
#include "Common/Cpp/Time.h"
#include "Pokemon/Pokemon_IvJudge.h"
#include "Pokemon/Pokemon_NatureChecker.h"
#include "VideoGames/PokemonSV/Inference/Battles/PokemonSV_OwnHpReader.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonSV{


//  Finds the first time that the HP goes up, from HP that is read many times per second.
class HealFinder{
public:
    struct Heal{
        uint16_t hp;
        bool to_max;    //  The HP is full now, so the heal may have been worth more.
    };
    enum class State{
        WAITING,
        FOUND,
        MISSED,     //  The HP went up, but not seen from start to end. A hit in between may hide in it.
    };

    //  The HP in one picture. Nothing if the bar is not there.
    void add(WallClock time, const std::optional<OwnHp>& hp);

    State state() const{ return m_state; }

    //  Only when FOUND.
    const Heal& heal() const{ return m_heal; }

    //  The last HP that stood still.
    const std::optional<OwnHp>& hp() const{ return m_still_hp; }

private:
    State m_state = State::WAITING;
    Heal m_heal{0, false};

    //  The HP that is on the screen now.
    std::optional<OwnHp> m_current_hp;
    WallClock m_current_start;
    WallClock m_current_end;
    size_t m_current_pictures = 0;

    std::optional<OwnHp> m_still_hp;
    WallClock m_still_end;
};


//  What the player looks for: one row of the stop conditions.
struct AttackWish{
    Pokemon::NatureCheckerFilter nature;
    Pokemon::IvJudgeFilter iv;
};


class AttackCheck{
public:
    //  For a wild Pokemon, which has no EVs.
    AttackCheck(uint8_t base_attack, uint8_t level, const std::vector<AttackWish>& wishes);

    //  False if every Attack stat can be a match.
    bool can_rule_out() const;

    //  The Attack stats that the target can have, and those that can be a match.
    const std::set<uint16_t>& possible() const{ return m_possible; }
    const std::set<uint16_t>& wanted() const{ return m_wanted; }

    enum class Verdict{
        FITS,           //  Can be a match. The rest is seen after the catch.
        DOES_NOT_FIT,   //  Is certainly not a match.
        UNSURE,         //  Can be a match with a higher heal, or if it changed its own Attack.
        IMPOSSIBLE,     //  The target can't have this Attack stat by itself.
    };
    Verdict check(const HealFinder::Heal& heal) const;

    //  For the log: which IVs the target has with this Attack stat.
    std::string describe(uint16_t attack) const;

private:
    uint8_t m_base_attack;
    uint8_t m_level;
    std::set<uint16_t> m_possible;
    std::set<uint16_t> m_wanted;
};


void add_tests_AttackCheck(UnitTestDatabase& database);


}
}
}
#endif
