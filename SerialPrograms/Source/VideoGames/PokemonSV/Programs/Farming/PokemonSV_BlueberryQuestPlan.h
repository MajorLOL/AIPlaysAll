/*  Blueberry Quest Plan
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: which Blueberry Quest to do next, and what to do with one that
 *  keeps failing. No console is needed here: it only decides.
 *
 */

#ifndef PokemonAutomation_PokemonSV_BlueberryQuestPlan_H
#define PokemonAutomation_PokemonSV_BlueberryQuestPlan_H

#include <cstdint>
#include <map>
#include <vector>
#include "VideoGames/PokemonSV/Options/PokemonSV_BBQuests.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonSV{


//  The BP of a quest for one player. 0 if this is not such a quest.
uint16_t blueberry_quest_BP(BBQuests quest);

//  What it costs to replace a quest. A bonus (red) quest costs more.
uint16_t blueberry_quest_reroll_price(BBQuests quest);

//  How long a quest takes, in seconds. THIS IS AN ESTIMATE, nobody measured it:
//  it adds up the waits of the routes in PokemonSV_BlueberryQuests.cpp and
//  PokemonSV_BlueberryCatchPhoto.cpp and guesses the rest (see the .cpp).
uint32_t blueberry_quest_estimated_seconds(BBQuests quest);

double blueberry_quest_BP_per_minute(BBQuests quest);


enum class BlueberryQuestOrder{
    LISTED,             //  Do all quests of the list from top to bottom, then read the list again.
    BP_PER_MINUTE,      //  Do the best quest of the list, then read the list again.
};

//  The quests to do before the list is read again. Bonus quests go first with
//  BP_PER_MINUTE: they block the place of the next bonus quest.
std::vector<BBQuests> order_blueberry_quests(std::vector<BBQuests> quests, BlueberryQuestOrder order);


enum class FailedQuestAction{
    TRY_AGAIN,
    SKIP,
    REROLL,
};

//  What to do with a quest that failed. "BP" is what the player has, or -1 if it
//  could not be read: nothing is bought then. With BP_PER_MINUTE, trying again
//  would choose the same quest every time, so it is skipped instead.
FailedQuestAction failed_quest_action(
    FailedQuestAction choice, BlueberryQuestOrder order,
    BBQuests quest, int BP
);


//  The quests that are left alone for a while.
class SkippedBlueberryQuests{
public:
    //  Ten quests bring the next bonus quest.
    static constexpr uint64_t SKIP_FOR_QUESTS = 10;

    //  "completed" is the number of quests that this run has completed so far.
    void skip(BBQuests quest, uint64_t completed);

    //  Take the skipped quests out of the list. If nothing else is left they all
    //  get another chance, so this only returns an empty list for an empty list.
    std::vector<BBQuests> filter(const std::vector<BBQuests>& quests, uint64_t completed);

private:
    std::map<BBQuests, uint64_t> m_skip_until;
};


void add_tests_BlueberryQuestPlan(UnitTestDatabase& database);


}
}
}
#endif
