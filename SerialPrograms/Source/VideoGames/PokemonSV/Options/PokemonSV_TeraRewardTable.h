/*  Tera Reward Table
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Stop at chosen rewards of Tera raids.
 */

#ifndef PokemonAutomation_PokemonSV_TeraRewardTable_H
#define PokemonAutomation_PokemonSV_TeraRewardTable_H

#include <map>
#include <string>
#include <vector>
#include "Common/Cpp/Options/EditableTableOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "CommonFramework/Language.h"
#include "CommonTools/Options/StringSelectOption.h"
#include "VideoGames/PokemonSV/Inference/Tera/PokemonSV_TeraRewardsReader.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonSV{


enum class TeraRewardMode{
    ONE_RAID,
    TOTAL,
};
struct TeraRewardRule{
    std::string slug;
    uint16_t count;
    TeraRewardMode mode;
};


class TeraRewardRow : public EditableTableRow{
public:
    TeraRewardRow(EditableTableOption& parent_table);
    virtual std::unique_ptr<EditableTableRow> clone() const override;

    TeraRewardRule snapshot() const;

public:
    StringSelectCell item;
    SimpleIntegerCell<uint16_t> count;
    EnumDropdownCell<TeraRewardMode> mode;
};

class TeraRewardTable : public EditableTableOption_t<TeraRewardRow>{
public:
    TeraRewardTable();

    std::vector<TeraRewardRule> rules() const;

    virtual std::vector<std::string> make_header() const override;
};



//  "seen" is what the list of a raid showed so far, "rows" what is on the screen
//  now. That is the same list again, or a lower part of it. This adds what is new.
void merge_reward_rows(std::vector<TeraReward>& seen, const std::vector<TeraReward>& rows);

//  Returns the first rule that is met, for example "2 x Ability Patch (in total)".
//  Returns an empty string if there is none.
//  "earlier" are the rewards of the raids before this one.
std::string find_met_reward_rule(
    const std::vector<TeraRewardRule>& rules,
    const std::vector<TeraReward>& raid,
    const std::map<std::string, uint64_t>& earlier
);


//  Keeps the rewards of all the raids of a run.
class TeraRewardTracker{
public:
    TeraRewardTracker(const TeraRewardTable& table);

    //  Forget everything.
    void start_run();

    //  Call this when a raid was won.
    void start_raid(Language language);

    //  Whether to read the rewards of this raid.
    bool active() const{ return m_active; }
    Language language() const{ return m_language; }

    //  Add the rows that are on the screen. Returns why the program has to stop,
    //  or an empty string.
    std::string add_rows(const std::vector<TeraReward>& rows);

    //  Call this when the raid is over. Returns how many raids in a row, including
    //  this one, had no reward that could be read.
    size_t end_raid();

private:
    const TeraRewardTable& m_table;
    Language m_language = Language::None;
    bool m_active = false;
    std::vector<TeraReward> m_raid;
    std::map<std::string, uint64_t> m_earlier;
    size_t m_unread_raids = 0;
};


void add_tests_TeraRewardTable(UnitTestDatabase& database);



}
}
}
#endif
