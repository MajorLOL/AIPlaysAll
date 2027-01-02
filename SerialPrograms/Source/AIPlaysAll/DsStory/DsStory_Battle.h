/*  AIPlaysAll Auto Story of the DS games: plays a battle
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Plays one battle of the game on a DsConsole, from its first picture until
 *  the player is back in the world: the fight itself (what to do is decided in
 *  DsStory_BattleChoice), and all that comes with it: new moves, the next
 *  Pokemon, a catch, evolutions.
 *
 *  It looks at the game's memory at every picture and only touches the screen
 *  when the game asks something. Then it looks whether the game took it. A
 *  touch that got lost is done again; a choice that the game refuses gets
 *  another one. When nothing helps it throws a BattleError that says what the
 *  game showed. Qt-free.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_DsStory_Battle_H
#define PokemonAutomation_AIPlaysAll_DsStory_Battle_H

#include <stdint.h>
#include <array>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>
#include "DsStory_BattleChoice.h"
#include "DsStory_Console.h"
#include "DsStory_Memory.h"

namespace PokemonAutomation{

class UnitTestDatabase;

namespace AIPlaysAll{
namespace DsStory{


struct BattleOutcome{
    enum class End : uint8_t{
        WON,
        LOST,           //  the game brings the player to the last Pokemon Center
        DRAW,           //  the same
        CAUGHT,
        RAN,
        ENEMY_FLED,
        LEFT_OPEN,      //  a shiny Pokemon that the plan leaves to the player
        UNKNOWN,        //  it is over, and nobody told how
    };
    struct Learned{
        uint16_t species = 0;
        uint16_t move = 0;
        uint16_t forgot = 0;    //  0: it had a free place
    };
    struct Evolved{
        uint16_t from = 0;
        uint16_t into = 0;
    };

    End end = End::UNKNOWN;
    BattleKind kind = BattleKind::WILD;
    std::array<uint16_t, 4> trainers{};
    std::vector<uint16_t> enemies;      //  the species that stood there, in that order
    uint16_t caught = 0;                //  species
    bool shiny = false;                 //  one of the enemies was

    uint32_t turns = 0;
    uint64_t pictures = 0;
    std::vector<ItemStack> used;        //  items and balls
    std::vector<Learned> learned;
    std::vector<Evolved> evolved;

    bool lost() const{ return end == End::LOST || end == End::DRAW; }
};
const char* to_string(BattleOutcome::End end);
//  In one line, for the log.
std::string describe(const BattleOutcome& outcome);

//  In one line what the game shows of the battle, for the log and for a
//  tester's report.
std::string describe(const BattleState& state);


class BattleError : public std::runtime_error{
public:
    //  "state" is what the game showed; it is part of what().
    BattleError(const std::string& problem, std::string state);
    const std::string& state() const{ return m_state; }

private:
    std::string m_state;
};


using BattleLog = std::function<void(const std::string&)>;

//  Call it when the screen belongs to a battle (Scene::BATTLE), or up to some
//  seconds before: when the field goes into one (FieldTask::ENCOUNTER). It
//  returns when the field, or another screen that isn't the battle's, is back.
//
//  Throws a BattleError, and what DsConsole::frame() throws when the player
//  stops the program.
BattleOutcome play_battle(DsConsole& console, const BattlePlan& plan, const BattleLog& log = nullptr);


void add_tests_DsStoryBattle(UnitTestDatabase& database);


}
}
}
#endif
