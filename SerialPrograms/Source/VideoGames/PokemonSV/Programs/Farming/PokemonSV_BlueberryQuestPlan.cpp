/*  Blueberry Quest Plan
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <string>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "PokemonSV_BlueberryQuestPlan.h"
#include "PokemonSV_BlueberryQuests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


uint16_t blueberry_quest_BP(BBQuests quest){
    //  https://bulbapedia.bulbagarden.net/wiki/Blueberry_Quest
    //  (Serebii has 40 for the TM and 20 for washing.)
    switch (quest){
    case BBQuests::auto_10:
    case BBQuests::make_tm:
    case BBQuests::pickup_10:
    case BBQuests::sneak_up:
    case BBQuests::travel_500:
    case BBQuests::catch_any:
        return 20;
    case BBQuests::photo_fly:
    case BBQuests::photo_swim:
    case BBQuests::photo_canyon:
    case BBQuests::photo_coastal:
    case BBQuests::photo_polar:
    case BBQuests::photo_savanna:
    case BBQuests::tera_self_defeat:
        return 30;
    case BBQuests::wash_pokemon:
    case BBQuests::wild_tera:
        return 100;
    case BBQuests::auto_30:
    case BBQuests::sandwich_three:
        return 130;
    case BBQuests::hatch_egg:
        return 200;
    default:
        break;
    }
    if (blue_quests.contains(quest)){
        return 40;      //  Catch a Pokemon of a type.
    }
    if (red_quests.contains(quest)){
        return 150;     //  Tera raid, sandwich of a flavor, photo of a type.
    }
    return 0;
}
uint16_t blueberry_quest_reroll_price(BBQuests quest){
    //  https://bulbapedia.bulbagarden.net/wiki/Blueberry_Quest
    //  https://www.serebii.net/scarletviolet/blueberryquests.shtml
    return red_quests.contains(quest) ? 50 : 10;
}
uint32_t blueberry_quest_estimated_seconds(BBQuests quest){
    //  ESTIMATES. The parts that most quests share, from the waits in the code
    //  plus a guess for the loading screens:
    const uint32_t READ_LIST    = 5;    //  Before and after each quest.
    const uint32_t FLY          = 20;   //  Open the map, move the cursor, land.
    const uint32_t RETURN       = 30;   //  return_to_plaza()
    const uint32_t DAY_SKIP     = 20;   //  HOME, date, back into the game.
    const uint32_t HEAL         = 25;   //  Heal at the plaza and fly to its middle again.
    const uint32_t BATTLE       = 40;   //  Beat or catch one wild Pokemon.
    const uint32_t GLIDE        = 20;   //  Walk and glide to the spot.
    const uint32_t BASE         = 2 * READ_LIST;

    switch (quest){
    case BBQuests::make_tm:
        return BASE + 45 + FLY;         //  3 seconds for each TM until one can be made.
    case BBQuests::travel_500:
        return BASE + 65 + FLY;         //  Runs for a minute.
    case BBQuests::sneak_up:
        return BASE + FLY + GLIDE + BATTLE + RETURN + DAY_SKIP;
    case BBQuests::tera_self_defeat:
        return BASE + FLY + GLIDE + BATTLE + RETURN + DAY_SKIP + HEAL;
    case BBQuests::auto_10:
        return BASE + 2 * 110;          //  Rounds of 110 seconds, about 5 or 6 wins in each.
    case BBQuests::auto_30:
        return BASE + 6 * 110;
    case BBQuests::wild_tera:
        return BASE + FLY + GLIDE + 60 + RETURN + DAY_SKIP + HEAL;
    case BBQuests::wash_pokemon:
        return BASE + FLY + 75 + RETURN;
    case BBQuests::tera_raid:
        return BASE + FLY + 2 * DAY_SKIP + 270 + RETURN + DAY_SKIP;
    case BBQuests::hatch_egg:
        return BASE + 15 + FLY + 400 + RETURN;
    default:
        break;
    }
    switch (quest){
    case BBQuests::sandwich_three:
    case BBQuests::bitter_sandwich:
    case BBQuests::sweet_sandwich:
    case BBQuests::salty_sandwich:
    case BBQuests::sour_sandwich:
    case BBQuests::spicy_sandwich:
        return BASE + FLY + 130 + RETURN;
    default:
        break;
    }
    if (blueberry_quest_BP(quest) == 40 || quest == BBQuests::catch_any){
        return BASE + FLY + GLIDE + BATTLE + RETURN + DAY_SKIP + FLY;
    }
    return BASE + FLY + GLIDE + 15 + RETURN;    //  A photo.
}
double blueberry_quest_BP_per_minute(BBQuests quest){
    return 60. * blueberry_quest_BP(quest) / blueberry_quest_estimated_seconds(quest);
}


std::vector<BBQuests> order_blueberry_quests(std::vector<BBQuests> quests, BlueberryQuestOrder order){
    if (order == BlueberryQuestOrder::LISTED || quests.empty()){
        return quests;
    }
    return {*std::max_element(
        quests.begin(), quests.end(),
        [](BBQuests x, BBQuests y){
            bool bonus_x = red_quests.contains(x);
            bool bonus_y = red_quests.contains(y);
            if (bonus_x != bonus_y){
                return bonus_y;
            }
            return blueberry_quest_BP_per_minute(x) < blueberry_quest_BP_per_minute(y);
        }
    )};
}


FailedQuestAction failed_quest_action(
    FailedQuestAction choice, BlueberryQuestOrder order,
    BBQuests quest, int BP
){
    if (choice == FailedQuestAction::TRY_AGAIN && order == BlueberryQuestOrder::BP_PER_MINUTE){
        return FailedQuestAction::SKIP;
    }
    if (choice == FailedQuestAction::REROLL && BP < (int)blueberry_quest_reroll_price(quest)){
        return FailedQuestAction::SKIP;
    }
    return choice;
}


void SkippedBlueberryQuests::skip(BBQuests quest, uint64_t completed){
    m_skip_until[quest] = completed + SKIP_FOR_QUESTS;
}
std::vector<BBQuests> SkippedBlueberryQuests::filter(const std::vector<BBQuests>& quests, uint64_t completed){
    std::vector<BBQuests> ret;
    for (BBQuests quest : quests){
        auto iter = m_skip_until.find(quest);
        if (iter == m_skip_until.end() || completed >= iter->second){
            ret.emplace_back(quest);
        }
    }
    if (ret.empty()){
        m_skip_until.clear();
        return quests;
    }
    return ret;
}



namespace{

class Test_BlueberryQuestPlan : public UnitTest{
public:
    Test_BlueberryQuestPlan()
        : UnitTest("PokemonSV::BlueberryQuestPlan")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using enum BBQuests;
        using Quests = std::vector<BBQuests>;

        //  Every quest that can come up has a price and a time.
        for (const std::set<BBQuests>* list : {&blue_quests, &red_quests}){
            for (BBQuests quest : *list){
                if (blueberry_quest_BP(quest) == 0 || blueberry_quest_estimated_seconds(quest) == 0){
                    return "No BP or time for quest " + std::to_string((int)quest) + ".";
                }
            }
        }
        if (blueberry_quest_BP(catch_fire) != 40 || blueberry_quest_BP(photo_fire) != 150 ||
            blueberry_quest_BP(sour_sandwich) != 150 || blueberry_quest_BP(UnableToDetect) != 0
        ){
            return "Wrong BP.";
        }

        //  Order.
        const Quests LIST{auto_10, travel_500, catch_any};
        if (order_blueberry_quests(LIST, BlueberryQuestOrder::LISTED) != LIST){
            return "The listed order was changed.";
        }
        if (order_blueberry_quests(LIST, BlueberryQuestOrder::BP_PER_MINUTE) != Quests{travel_500}){
            return "Did not choose the quest with the most BP per minute.";
        }
        //  This bonus quest is slow, but it blocks the next one.
        if (order_blueberry_quests({travel_500, auto_30}, BlueberryQuestOrder::BP_PER_MINUTE) != Quests{auto_30}){
            return "The bonus quest did not go first.";
        }
        if (!order_blueberry_quests({}, BlueberryQuestOrder::BP_PER_MINUTE).empty()){
            return "Chose a quest from an empty list.";
        }

        //  Failed quests.
        using enum FailedQuestAction;
        const BlueberryQuestOrder LISTED = BlueberryQuestOrder::LISTED;
        const BlueberryQuestOrder BEST = BlueberryQuestOrder::BP_PER_MINUTE;
        if (failed_quest_action(TRY_AGAIN, LISTED, auto_10, 5000) != TRY_AGAIN ||
            failed_quest_action(TRY_AGAIN, BEST, auto_10, 5000) != SKIP ||
            failed_quest_action(SKIP, LISTED, auto_10, 5000) != SKIP ||
            failed_quest_action(REROLL, LISTED, auto_10, 10) != REROLL ||
            failed_quest_action(REROLL, BEST, auto_10, 9) != SKIP ||
            failed_quest_action(REROLL, LISTED, photo_fire, 50) != REROLL ||
            failed_quest_action(REROLL, LISTED, photo_fire, 49) != SKIP ||
            failed_quest_action(REROLL, LISTED, auto_10, -1) != SKIP
        ){
            return "Wrong action for a failed quest.";
        }
        return true;
    }
};

class Test_SkippedBlueberryQuests : public UnitTest{
public:
    Test_SkippedBlueberryQuests()
        : UnitTest("PokemonSV::SkippedBlueberryQuests")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using enum BBQuests;
        using Quests = std::vector<BBQuests>;

        const Quests LIST{auto_10, travel_500, catch_any};
        SkippedBlueberryQuests skipped;
        if (skipped.filter(LIST, 3) != LIST){
            return "Something was skipped without a failure.";
        }
        skipped.skip(travel_500, 3);
        if (skipped.filter(LIST, 3) != Quests{auto_10, catch_any} ||
            skipped.filter(LIST, 12) != Quests{auto_10, catch_any}
        ){
            return "The failed quest was not skipped.";
        }
        if (skipped.filter(LIST, 13) != LIST){
            return "The failed quest got no second chance.";
        }

        //  Only failed quests left: try them all again.
        skipped.skip(auto_10, 13);
        skipped.skip(travel_500, 13);
        if (skipped.filter({auto_10, travel_500}, 13) != Quests{auto_10, travel_500} ||
            skipped.filter(LIST, 13) != LIST
        ){
            return "Stuck with only failed quests.";
        }
        if (!skipped.filter({}, 13).empty()){
            return "Quests from an empty list.";
        }
        return true;
    }
};

}

void add_tests_BlueberryQuestPlan(UnitTestDatabase& database){
    database.add<Test_BlueberryQuestPlan>();
    database.add<Test_SkippedBlueberryQuests>();
}


}
}
}
