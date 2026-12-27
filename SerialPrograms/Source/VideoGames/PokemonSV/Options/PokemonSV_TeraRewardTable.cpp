/*  Tera Reward Table
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "PokemonSV_TeraRewardTable.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


const EnumDropdownDatabase<TeraRewardMode>& TERA_REWARD_MODES(){
    static const EnumDropdownDatabase<TeraRewardMode> database({
        {TeraRewardMode::ONE_RAID,  "one-raid", "In one raid"},
        {TeraRewardMode::TOTAL,     "total",    "In total"},
    });
    return database;
}


TeraRewardRow::TeraRewardRow(EditableTableOption& parent_table)
    : EditableTableRow(parent_table)
    , item(TERA_REWARD_NAMES(), LockMode::UNLOCK_WHILE_RUNNING, "ability-patch")
    , count(LockMode::UNLOCK_WHILE_RUNNING, 1, 1, 999)
    , mode(TERA_REWARD_MODES(), LockMode::UNLOCK_WHILE_RUNNING, TeraRewardMode::ONE_RAID)
{
    PA_ADD_OPTION(item);
    PA_ADD_OPTION(count);
    PA_ADD_OPTION(mode);
}
std::unique_ptr<EditableTableRow> TeraRewardRow::clone() const{
    std::unique_ptr<TeraRewardRow> ret(new TeraRewardRow(parent()));
    ret->item.set_by_index(item.index());
    ret->count.set(count);
    ret->mode.set(mode);
    return ret;
}
TeraRewardRule TeraRewardRow::snapshot() const{
    return TeraRewardRule{item.slug(), count, mode};
}


TeraRewardTable::TeraRewardTable()
    : EditableTableOption_t<TeraRewardRow>(
        "<b>Stop at Rewards:</b> (experimental)<br>"
        "Stop the program if the rewards contain this many of one of these items. Leave the table empty to turn this off.<br>"
        "The program stops while the rewards are on the screen. That is before the next save, so resetting the game then brings you back to the front of this raid.<br>"
        "This needs the game language. It was not tested with a real game yet. "
        "The program stops with an error if it cannot read any reward in 3 raids in a row.",
        LockMode::UNLOCK_WHILE_RUNNING
    )
{}
std::vector<TeraRewardRule> TeraRewardTable::rules() const{
    return snapshot<TeraRewardRule>();
}
std::vector<std::string> TeraRewardTable::make_header() const{
    return {
        "Item",
        "Amount",
        "Counted",
    };
}



void merge_reward_rows(std::vector<TeraReward>& seen, const std::vector<TeraReward>& rows){
    //  Find out how far the list was moved. Rows without a name fit everywhere.
    size_t best_shift = seen.size();
    int best_score = 0;
    for (size_t shift = seen.size(); shift-- > 0;){
        int score = 0;
        for (size_t c = 0; c < rows.size() && shift + c < seen.size(); c++){
            const std::string& slug0 = seen[shift + c].slug;
            const std::string& slug1 = rows[c].slug;
            if (slug0.empty() || slug1.empty()){
                continue;
            }
            score += slug0 == slug1 ? 1 : -2;
        }
        //  If more than one is possible, take the one that adds the fewest rewards.
        if (score >= best_score){
            best_score = score;
            best_shift = shift;
        }
    }

    for (size_t c = 0; c < rows.size(); c++){
        size_t index = best_shift + c;
        if (index >= seen.size()){
            seen.emplace_back(rows[c]);
        }else if (seen[index].slug.empty()){
            seen[index] = rows[c];
        }
    }
}


std::string find_met_reward_rule(
    const std::vector<TeraRewardRule>& rules,
    const std::vector<TeraReward>& raid,
    const std::map<std::string, uint64_t>& earlier
){
    for (const TeraRewardRule& rule : rules){
        uint64_t count = 0;
        for (const TeraReward& reward : raid){
            if (reward.slug == rule.slug){
                count += reward.count;
            }
        }
        //  Without one of them in this raid, there is nothing new to stop for.
        if (count == 0){
            continue;
        }
        if (rule.mode == TeraRewardMode::TOTAL){
            auto iter = earlier.find(rule.slug);
            if (iter != earlier.end()){
                count += iter->second;
            }
        }
        if (count < rule.count){
            continue;
        }
        size_t index = TERA_REWARD_NAMES()->search_index_by_slug(rule.slug);
        return std::to_string(count) + " x "
            + (index == SIZE_MAX ? rule.slug : (*TERA_REWARD_NAMES())[index].display_name)
            + (rule.mode == TeraRewardMode::TOTAL ? " (in total)" : " (in one raid)");
    }
    return "";
}


TeraRewardTracker::TeraRewardTracker(const TeraRewardTable& table)
    : m_table(table)
{}
void TeraRewardTracker::start_run(){
    m_active = false;
    m_raid.clear();
    m_earlier.clear();
    m_unread_raids = 0;
}
void TeraRewardTracker::start_raid(Language language){
    m_active = m_table.current_rows() > 0;
    m_language = language;
    m_raid.clear();
}
std::string TeraRewardTracker::add_rows(const std::vector<TeraReward>& rows){
    merge_reward_rows(m_raid, rows);
    return find_met_reward_rule(m_table.rules(), m_raid, m_earlier);
}
size_t TeraRewardTracker::end_raid(){
    if (!m_active){
        return 0;
    }
    m_active = false;

    bool read = false;
    for (const TeraReward& reward : m_raid){
        if (!reward.slug.empty()){
            m_earlier[reward.slug] += reward.count;
            read = true;
        }
    }
    m_raid.clear();
    m_unread_raids = read ? 0 : m_unread_raids + 1;
    return m_unread_raids;
}





namespace{

std::vector<TeraReward> make_rows(const std::vector<std::pair<std::string, uint16_t>>& items){
    std::vector<TeraReward> ret;
    for (const auto& item : items){
        ret.emplace_back(TeraReward{item.first, item.second});
    }
    return ret;
}
std::string to_str(const std::vector<TeraReward>& rows){
    std::string ret;
    for (const TeraReward& row : rows){
        ret += (ret.empty() ? "" : ", ") + (row.slug.empty() ? "?" : row.slug) + " x" + std::to_string(row.count);
    }
    return "[" + ret + "]";
}

class Test_TeraRewardMerge : public UnitTest{
    using Rows = std::vector<std::pair<std::string, uint16_t>>;
public:
    Test_TeraRewardMerge(const std::string& name, const Rows& seen, const Rows& rows, const Rows& expected)
        : UnitTest("PokemonSV::TeraRewardTable - merge: " + name)
        , m_seen(make_rows(seen))
        , m_rows(make_rows(rows))
        , m_expected(make_rows(expected))
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::vector<TeraReward> actual = m_seen;
        merge_reward_rows(actual, m_rows);
        if (to_str(actual) != to_str(m_expected)){
            return "Expected " + to_str(m_expected) + ", got " + to_str(actual);
        }
        return true;
    }

private:
    const std::vector<TeraReward> m_seen;
    const std::vector<TeraReward> m_rows;
    const std::vector<TeraReward> m_expected;
};

class Test_TeraRewardCount : public UnitTest{
public:
    Test_TeraRewardCount(const std::string& text, uint16_t expected)
        : UnitTest("PokemonSV::TeraRewardTable - count: \"" + text + "\"")
        , m_text(text)
        , m_expected(expected)
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        uint16_t actual = parse_reward_count(m_text);
        if (actual != m_expected){
            return "Expected " + std::to_string(m_expected) + ", got " + std::to_string(actual);
        }
        return true;
    }

private:
    const std::string m_text;
    const uint16_t m_expected;
};

class Test_TeraRewardTracker : public UnitTest{
public:
    Test_TeraRewardTracker()
        : UnitTest("PokemonSV::TeraRewardTable - stop at rewards")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        TeraRewardTable table;
        TeraRewardTracker tracker(table);
        tracker.start_run();
        tracker.start_raid(Language::English);
        if (tracker.active() || tracker.end_raid() != 0){
            return "An empty table should be off.";
        }

        auto add = [&](const char* slug, uint16_t count, TeraRewardMode mode){
            std::unique_ptr<TeraRewardRow> row(new TeraRewardRow(table));
            row->item.set_by_slug(slug);
            row->count.set(count);
            row->mode.set(mode);
            table.append_row(std::move(row));
        };
        add("ability-patch", 2, TeraRewardMode::ONE_RAID);
        add("bottle-cap", 3, TeraRewardMode::TOTAL);

        //  From the settings and back.
        TeraRewardTable copy;
        copy.load_json(table.to_json());
        std::vector<TeraRewardRule> rules = copy.rules();
        if (rules.size() != 2 || rules[1].slug != "bottle-cap" || rules[1].count != 3 || rules[1].mode != TeraRewardMode::TOTAL){
            return "The table was not saved.";
        }

        auto raid = [&](const std::vector<TeraReward>& rows){
            tracker.start_raid(Language::English);
            std::string reason = tracker.add_rows(rows);
            //  The list is still there, because the button press was lost.
            std::string again = tracker.add_rows(rows);
            return again == reason ? reason : reason + " / " + again;
        };
        std::string reason = raid(make_rows({{"exp-candy-l", 3}, {"ability-patch", 1}, {"bottle-cap", 1}}));
        if (!reason.empty() || tracker.end_raid() != 0){
            return "Stopped too early: " + reason;
        }
        reason = raid(make_rows({{"ability-patch", 1}, {"bottle-cap", 1}}));
        if (!reason.empty() || tracker.end_raid() != 0){
            return "Two patches in two raids are not two in one raid: " + reason;
        }
        for (size_t c = 1; c <= 3; c++){
            reason = raid(make_rows({{"", 1}, {"", 1}}));
            if (!reason.empty() || tracker.end_raid() != c){
                return "Raids without a name are counted wrong.";
            }
        }
        reason = raid(make_rows({{"exp-candy-l", 3}, {"bottle-cap", 1}}));
        if (reason != "3 x Bottle Cap (in total)"){
            return "Wrong reason for the third Bottle Cap: \"" + reason + "\"";
        }
        if (tracker.end_raid() != 0){
            return "A raid with names should clear the counter.";
        }
        reason = raid(make_rows({{"exp-candy-l", 3}}));
        if (!reason.empty()){
            return "There is no Bottle Cap in this raid: " + reason;
        }
        tracker.end_raid();
        reason = raid(make_rows({{"ability-patch", 1}, {"exp-candy-l", 3}, {"ability-patch", 1}}));
        if (reason != "2 x Ability Patch (in one raid)"){
            return "Wrong reason for two patches: \"" + reason + "\"";
        }
        tracker.start_run();
        reason = raid(make_rows({{"bottle-cap", 2}}));
        if (!reason.empty()){
            return "A new run starts at zero: " + reason;
        }
        return true;
    }
};

//  Every item to choose from can be read in every language, also with a number
//  behind it. And the items that are not in the list are not taken for one that is.
class Test_TeraRewardNames : public UnitTest{
public:
    Test_TeraRewardNames()
        : UnitTest("PokemonSV::TeraRewardTable - names")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        size_t names = 0;
        for (const char* file : {"PokemonSV/ItemPrinterPrizeOCR.json", "PokemonSV/Picnic/SandwichCondimentOCR.json"}){
            const std::string path = RESOURCE_PATH() + file;
            const JsonValue json = load_json_file(path);
            for (const auto& item : json.to_object_throw(path)){
                const Language language = language_code_to_enum(item.first);
                if (!TeraRewardNameReader::languages()[language]){
                    return "The language is missing: " + item.first;
                }
                for (const StringSelectEntry& reward : TERA_REWARD_NAMES()->case_list()){
                    const JsonArray* texts = item.second.to_object_throw(path).get_array(reward.slug);
                    if (texts == nullptr){
                        continue;
                    }
                    names++;
                    const std::string& name = (*texts)[0].to_string_throw(path);
                    for (const char* number : {"", " \xc3\x97""3", "x12"}){
                        TeraReward actual = match_reward_text(language, name + number);
                        if (actual.slug != reward.slug){
                            return "\"" + name + number + "\" (" + item.first + ") was read as: \"" + actual.slug + "\"";
                        }
                        const uint16_t count = number[0] == 0 ? 1 : number[0] == 'x' ? 12 : 3;
                        if (actual.count != count){
                            return "\"" + name + number + "\" has the wrong number: " + std::to_string(actual.count);
                        }
                    }
                }
            }
        }
        if (names != TERA_REWARD_NAMES()->size() * 9){
            return "Not every item has a name in 9 languages: " + std::to_string(names);
        }

        //  Rewards that have no list of names here.
        for (const char* name : {
            "Rare Candy", "Adamant Mint", "Timid Mint", "Bold Mint", "Quiet Mint", "Health Feather", "Muscle Feather",
            "Swift Feather", "Oran Berry", "Sitrus Berry", "Tamato Berry", "Ditto Goo", "Eevee Fur", "Gastly Gas",
            "Nacli Salt", "Finizen Mucus", "Tinkatink Hair", "TM171", "Next", "Rewards",
        }){
            TeraReward actual = match_reward_text(Language::English, std::string(name) + " x1");
            if (TERA_REWARD_NAMES()->search_index_by_slug(actual.slug) != SIZE_MAX){
                return "\"" + std::string(name) + "\" was read as: " + actual.slug;
            }
        }
        return true;
    }
};

}

void add_tests_TeraRewardTable(UnitTestDatabase& database){
    using Rows = std::vector<std::pair<std::string, uint16_t>>;
    database.add<Test_TeraRewardMerge>("first look", Rows{}, Rows{{"a", 1}, {"", 1}, {"b", 2}}, Rows{{"a", 1}, {"", 1}, {"b", 2}});
    database.add<Test_TeraRewardMerge>("same list", Rows{{"a", 1}, {"a", 1}, {"b", 2}}, Rows{{"a", 1}, {"a", 1}, {"b", 2}}, Rows{{"a", 1}, {"a", 1}, {"b", 2}});
    database.add<Test_TeraRewardMerge>("one row read differently", Rows{{"a", 1}, {"b", 1}, {"c", 2}, {"d", 1}}, Rows{{"a", 1}, {"b", 1}, {"x", 2}, {"d", 1}}, Rows{{"a", 1}, {"b", 1}, {"c", 2}, {"d", 1}});
    database.add<Test_TeraRewardMerge>("name read later", Rows{{"a", 1}, {"", 1}}, Rows{{"a", 1}, {"b", 1}}, Rows{{"a", 1}, {"b", 1}});
    database.add<Test_TeraRewardMerge>("moved by two", Rows{{"a", 1}, {"b", 1}, {"c", 2}, {"d", 1}}, Rows{{"c", 2}, {"d", 1}, {"e", 1}, {"f", 4}}, Rows{{"a", 1}, {"b", 1}, {"c", 2}, {"d", 1}, {"e", 1}, {"f", 4}});
    database.add<Test_TeraRewardMerge>("moved past the end", Rows{{"a", 1}, {"b", 1}}, Rows{{"c", 2}, {"d", 1}}, Rows{{"a", 1}, {"b", 1}, {"c", 2}, {"d", 1}});
    database.add<Test_TeraRewardCount>("Exp. Candy XL", (uint16_t)1);
    database.add<Test_TeraRewardCount>("Exp. Candy XL x3", (uint16_t)3);
    database.add<Test_TeraRewardCount>("Exp. Candy L\xc3\x97""12 ", (uint16_t)12);
    database.add<Test_TeraRewardCount>("Bottle Cap 2", (uint16_t)2);
    database.add<Test_TeraRewardCount>("Bottle Cap 0", (uint16_t)1);
    database.add<Test_TeraRewardCount>("Bottle Cap 20261227", (uint16_t)1);
    database.add<Test_TeraRewardCount>("", (uint16_t)1);
    database.add<Test_TeraRewardTracker>();
    database.add<Test_TeraRewardNames>();
}



}
}
}
