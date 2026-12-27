/*  AIPlaysAll Arknights: the Workshop of the Base
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Makes what the player chose, one at a time: open the Base, the room with
 *  the word Workshop, "Tap to process", the material by its name, Min, Start.
 *  What the game says ends it: too few materials, too little LMD, or an
 *  operator without Morale.
 *
 *  What can be made, and what it takes, is what the game itself says (English
 *  version, December 2026). Taking furniture apart is left out: what is gone
 *  does not come back.
 *
 *  How the overview of the Base is laid out follows ArknightsAutoHelper (MIT,
 *  see CREDITS.md). Of the Workshop's own page no picture was found: its words
 *  are the game's, the way through it is worked out from them and from guides.
 *
 *  Experimental: not tried on a phone yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ArknightsWorkshop_H
#define PokemonAutomation_AIPlaysAll_ArknightsWorkshop_H

#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <QPoint>
#include <QString>
#include "AIPlaysAll_PhoneGame.h"

namespace PokemonAutomation{
    class StringSelectDatabase;
    class UnitTestDatabase;
namespace AIPlaysAll{
namespace Arknights{


//  The tabs of the Workshop, by the words on them.
enum class WorkshopTab{
    UPGRADE,        //  Upgrade Materials
    SKILL,          //  Skill Summary
    CHIP,           //  Chip
    BUILDING,       //  Building Materials
};
QString workshop_tab_words(WorkshopTab tab);

struct WorkshopFormula{
    const char* name;
    WorkshopTab tab;
    int makes;      //  how many at a time
    int lmd;        //  what that costs
};
//  All that the Workshop makes, without the furniture parts.
const std::vector<WorkshopFormula>& workshop_formulas();
//  Nothing: the Workshop does not make this.
const WorkshopFormula* workshop_formula(const std::string& name);
//  The same names, to choose from.
std::shared_ptr<const StringSelectDatabase> workshop_database();


//  The room in the overview of the Base: its word, or where it must be from the rooms around it.
std::optional<QPoint> workshop_room(const PhoneGame::Screen& screen);
//  The list to choose a material from: two of its tabs or more.
bool workshop_list_is_open(const PhoneGame::Screen& screen);
//  Where a name stands (its first line, when it runs on over two).
std::optional<PhoneGame::Found> workshop_name_on(const PhoneGame::Screen& screen, const std::string& name);

//  Why the game does not make any more of it. NOTHING: it does not say.
enum class WorkshopEnd{
    NOTHING,
    MATERIALS,
    LMD,
    MORALE,
};
WorkshopEnd workshop_end(const PhoneGame::Screen& screen);


void add_tests_ArknightsWorkshop(UnitTestDatabase& database);


}
}
}
#endif
