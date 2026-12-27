/*  AIPlaysAll Arknights: the list of the player's operators
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Goes through the game's Operator page, from its start to its end, and
 *  writes down who is on it. A card has the operator's name and level in
 *  words; how many stars someone has and their class follow from the name.
 *  The Elite phase, the Potential and the skills are pictures on a card: the
 *  phase is only written down where the level proves it (a level above 80 is
 *  Elite 2), the others not at all.
 *
 *  Who there is, with how many stars and which class, is what the game itself
 *  says (English version, December 2026).
 *
 *  Experimental: not tried on a phone yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ArknightsOperators_H
#define PokemonAutomation_AIPlaysAll_ArknightsOperators_H

#include <optional>
#include <string>
#include <vector>
#include <QByteArray>
#include <QDateTime>
#include <QRect>
#include <QString>
#include "AIPlaysAll_PhoneGame.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace AIPlaysAll{
namespace Arknights{


struct OperatorFact{
    const char* name;       //  as the English game writes it (UTF-8)
    int stars;
    const char* job;        //  Guard, Medic, ...
};
//  Everyone that a player can have.
const std::vector<OperatorFact>& operator_facts();

//  The highest level that someone with so many stars can have.
int highest_level(int stars);
//  The Elite phase, when no other one is possible at this level.
std::optional<int> proven_elite(int stars, int level);


//  ---- One page

struct OperatorCard{
    const OperatorFact* who = nullptr;      //  nullptr: the name could not be read
    std::optional<int> level;
    int row = 0;
    int column = 0;                         //  counted from the first level that was read on the page
    QRect place;                            //  around where the name stands (empty: no level to go by)
    bool whole = true;                      //  not cut off by the edge of the screen
};
struct OperatorPage{
    std::vector<OperatorCard> cards;
    //  In every row the first name stands left of the first level: normal where the page cuts a card in two, but not at the
    //  start of the list. There it means that the level does not stand at the left of a card.
    bool level_after_name = false;
};
OperatorPage operators_on_page(const PhoneGame::Screen& screen);


//  ---- All of them

struct OperatorEntry{
    const OperatorFact* who = nullptr;
    std::optional<int> level;
    std::optional<int> elite;
};
struct OperatorList{
    std::vector<OperatorEntry> operators;   //  in the order of the page
    int not_read = 0;                       //  cards whose name could not be read
    QStringList near_those;                 //  for each of them: whom it is near
};

QByteArray operators_csv(const OperatorList& list);
QByteArray operators_json(const OperatorList& list, const QDateTime& time);
//  Both files, beside each other, in this folder (which is made). Their name without the end; empty: could not be written.
QString save_operators(const OperatorList& list, const QString& folder, const QDateTime& time);


void add_tests_ArknightsOperators(UnitTestDatabase& database);


}
}
}
#endif
