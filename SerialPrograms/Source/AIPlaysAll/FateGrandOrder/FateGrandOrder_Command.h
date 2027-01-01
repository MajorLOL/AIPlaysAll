/*  AIPlaysAll Fate/Grand Order: what to do in a battle, as text
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Two texts of Fate/Grand Automata (FGA, MIT, see CREDITS.md), so that a
 *  command that somebody shared for FGA works here as it is:
 *
 *    - the skill command: which skills, Noble Phantasms and targets in which
 *      turn, such as "abc,#,def1g4,#,j2hi5n1".
 *    - the card priority: the order of the nine kinds of command cards, such as
 *      "WB, WA, WQ, B, A, Q, RB, RA, RQ". A line for each wave, as in FGA, and
 *      within a line a part for each turn, which FGA does not have.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_FateGrandOrder_Command_H
#define PokemonAutomation_AIPlaysAll_FateGrandOrder_Command_H

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace FateGrandOrder{


//  ---- The skill command
//
//      a b c       skills 1, 2, 3 of the first Servant; d e f of the second, g h i of the third
//      j k l       the skills of the Master (Mystic Code)
//      o           a Command Spell: NP to full
//      1 2 3       behind a skill: the Servant it is for
//      7 8         behind a skill: the left or the right one of two
//      M           behind a skill: it transforms the Servant
//      [Ch2A] ...  behind a skill: the choice in its window (Ch2A, Ch2B, Ch3A, Ch3B, Ch3C)
//      ( )         behind a skill of a Servant: several of these, one after the other
//      4 5 6       the Noble Phantasm of the first, second, third Servant
//      n1 n2       cards to play before the Noble Phantasms
//      t1 t2 t3    the enemy to attack
//      x13         Order Change: the first Servant for the third one on the bench
//      0           nothing this turn
//      ,           the next turn
//      ,#,         the next wave

enum class Target{
    FIRST,
    SECOND,
    THIRD,
    LEFT,
    RIGHT,
    OPTION_1,       //  "K" and "U": the old way of writing Ch2A and Ch2B
    OPTION_2,
    TRANSFORM,
    TWO_A,
    TWO_B,
    THREE_A,
    THREE_B,
    THREE_C,
};

struct Action{
    enum class Kind{
        SKILL,          //  which: 0 to 8
        MASTER_SKILL,   //  which: 0 to 2
        COMMAND_SPELL,
        ENEMY,          //  which: 0 to 2
        ORDER_CHANGE,   //  which: 0 to 2 on the field, other: 0 to 2 on the bench
        ATTACK,         //  phantasms and cards_first
    };
    Kind kind = Kind::ATTACK;
    int which = 0;
    int other = 0;
    std::vector<Target> targets;
    std::vector<int> phantasms;     //  0 to 2, in the order they were written
    int cards_first = 0;
};

class SkillCommand{
public:
    //  False when the text is not a command: "error" says why, for the user.
    static bool parse(const std::string& text, SkillCommand& command, std::string& error);

    //  What to do in a turn of a wave, both from 0. Nothing beyond the end of the text.
    const std::vector<Action>& at(size_t wave, size_t turn) const;
    //  Nothing is written for this turn of this wave, and there is something for a later wave.
    bool waits_for_wave(size_t wave, size_t turn) const;
    bool empty() const;
    size_t waves() const{ return m_waves.size(); }

private:
    std::vector<std::vector<std::vector<Action>>> m_waves;
};


//  ---- The levels of a support

//  "1, 3", "13" or "1 3": the numbers from 1 to "most" that somebody chose. They are kept from 0. False: "error" says why not.
bool parse_numbers(const std::string& text, int most, std::vector<int>& numbers, std::string& error);

//  The 5 in "Excalibur Lv.5", as the text finder reads it. Nothing when there is no level from 1 to 5 at the end.
std::optional<int> phantasm_level(const std::string& text);


//  ---- The card priority

enum class CardType{
    BUSTER,
    ARTS,
    QUICK,
    UNKNOWN,
};
enum class Affinity{
    NORMAL,
    WEAK,           //  "Effective"
    RESIST,
};
struct Card{
    CardType type = CardType::UNKNOWN;
    Affinity affinity = Affinity::NORMAL;
    bool stunned = false;
};

class CardPriority{
public:
    CardPriority();                 //  WB, WA, WQ, B, A, Q, RB, RA, RQ
    //  One line for each wave (the last one goes on for the waves after it), and in it a part for each turn with ";"
    //  between them (the last one goes on for the turns after it). An empty text is the usual order.
    static bool parse(const std::string& text, CardPriority& priority, std::string& error);

    //  The five cards by number (0 to 4), the best first; the unknown and the stunned ones last. Wave and turn from 0.
    std::vector<int> order(const std::array<Card, 5>& cards, size_t wave, size_t turn) const;

private:
    //  For each wave, for each turn. Never empty.
    std::vector<std::vector<std::vector<Card>>> m_waves;
};


}
}
}
#endif
