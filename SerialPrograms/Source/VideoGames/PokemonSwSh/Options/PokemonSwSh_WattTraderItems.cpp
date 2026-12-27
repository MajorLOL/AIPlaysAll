/*  Watt Trader Items
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: what the traders in the Wild Area sell for Watts, and how to know it by its name.
 */

#include <utility>
#include <QString>
#include <QStringList>
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonTools.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonTools/OCR/OCR_SmallDictionaryMatcher.h"
#include "CommonTools/OCR/OCR_StringMatchResult.h"
#include "Tests/TestUtils.h"
#include "PokemonSwSh_WattTraderItems.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


namespace{

//  The moves of TR00 to TR99.
const char* const TECHNICAL_RECORDS[] = {
    "Swords Dance", "Body Slam", "Flamethrower", "Hydro Pump", "Surf",    //  00
    "Ice Beam", "Blizzard", "Low Kick", "Thunderbolt", "Thunder",    //  05
    "Earthquake", "Psychic", "Agility", "Focus Energy", "Metronome",    //  10
    "Fire Blast", "Waterfall", "Amnesia", "Leech Life", "Tri Attack",    //  15
    "Substitute", "Reversal", "Sludge Bomb", "Spikes", "Outrage",    //  20
    "Psyshock", "Endure", "Sleep Talk", "Megahorn", "Baton Pass",    //  25
    "Encore", "Iron Tail", "Crunch", "Shadow Ball", "Future Sight",    //  30
    "Uproar", "Heat Wave", "Taunt", "Trick", "Superpower",    //  35
    "Skill Swap", "Blaze Kick", "Hyper Voice", "Overheat", "Cosmic Power",    //  40
    "Muddy Water", "Iron Defense", "Dragon Claw", "Bulk Up", "Calm Mind",    //  45
    "Leaf Blade", "Dragon Dance", "Gyro Ball", "Close Combat", "Toxic Spikes",    //  50
    "Flare Blitz", "Aura Sphere", "Poison Jab", "Dark Pulse", "Seed Bomb",    //  55
    "X-Scissor", "Bug Buzz", "Dragon Pulse", "Power Gem", "Focus Blast",    //  60
    "Energy Ball", "Brave Bird", "Earth Power", "Nasty Plot", "Zen Headbutt",    //  65
    "Flash Cannon", "Leaf Storm", "Power Whip", "Gunk Shot", "Iron Head",    //  70
    "Stone Edge", "Stealth Rock", "Grass Knot", "Sludge Wave", "Heavy Slam",    //  75
    "Electro Ball", "Foul Play", "Stored Power", "Ally Switch", "Scald",    //  80
    "Work Up", "Wild Charge", "Drill Run", "Heat Crash", "Hurricane",    //  85
    "Play Rough", "Venom Drench", "Dazzling Gleam", "Darkest Lariat", "High Horsepower",    //  90
    "Throat Chop", "Pollen Puff", "Psychic Fangs", "Liquidation", "Body Press",    //  95
};
static_assert(sizeof(TECHNICAL_RECORDS) / sizeof(TECHNICAL_RECORDS[0]) == 100);

struct ItemEntry{
    const char* slug;
    const char* name;
};
const ItemEntry ITEMS[] = {
    {"wishing-piece",   "Wishing Piece"},
    {"dream-ball",      "Dream Ball"},
    {"beast-ball",      "Beast Ball"},
    {"net-ball",        "Net Ball"},
    {"dive-ball",       "Dive Ball"},
    {"nest-ball",       "Nest Ball"},
    {"repeat-ball",     "Repeat Ball"},
    {"timer-ball",      "Timer Ball"},
    {"luxury-ball",     "Luxury Ball"},
    {"dusk-ball",       "Dusk Ball"},
    {"heal-ball",       "Heal Ball"},
    {"quick-ball",      "Quick Ball"},
    {"hyper-potion",    "Hyper Potion"},
};

struct NamedItem{
    const char* slug;
    std::vector<std::pair<const char*, const char*>> names;
};
//  What PokeballNameOCR.json does not have.
const NamedItem OTHER_NAMES[] = {
    {"wishing-piece", {
        {"eng", "Wishing Piece"}, {"fra", "Morceau V\u0153u"}, {"deu", "Wunschbrocken"},
        {"ita", "Desioblocco"}, {"spa", "Trozo Deseo"},
        {"jpn", "\u306d\u304c\u3044\u306e\u304b\u305f\u307e\u308a"},
        {"kor", "\uc18c\uc6d0\uc758\ub369\uc5b4\ub9ac"},
        {"chi_sim", "\u8bb8\u613f\u661f\u5757"}, {"chi_tra", "\u8a31\u9858\u661f\u584a"},
    }},
    {"hyper-potion", {
        {"eng", "Hyper Potion"}, {"fra", "Hyper Potion"}, {"deu", "Hypertrank"},
        {"ita", "Iperpozione"}, {"spa", "Hiperpoci\u00f3n"},
        {"jpn", "\u3059\u3054\u3044\u30ad\u30ba\u3050\u3059\u308a"},
        {"kor", "\uace0\uae09\uc0c1\ucc98\uc57d"},
        {"chi_sim", "\u5389\u5bb3\u4f24\u836f"}, {"chi_tra", "\u5389\u5bb3\u50b7\u85e5"},
    }},
};


//  All balls, not only those that are sold here: so one ball is not taken for another.
JsonObject make_names(){
    std::string path = RESOURCE_PATH() + "Pokemon/PokeballNameOCR.json";
    JsonValue json = load_json_file(path);
    JsonObject ret = std::move(json.to_object_throw(path));
    for (auto& language : ret){
        JsonObject& names = language.second.to_object_throw(path);
        for (const NamedItem& item : OTHER_NAMES){
            for (const auto& name : item.names){
                if (language.first == name.first){
                    JsonArray list;
                    list.push_back(std::string(name.second));
                    names[item.slug] = std::move(list);
                }
            }
        }
    }
    return ret;
}

class WattTraderNames : public OCR::SmallDictionaryMatcher{
public:
    //  Stricter than for Balls in a battle: "na11Pch" must not be a "Net Ball".
    static constexpr double MAX_LOG10P = -3.00;
    static constexpr double MAX_LOG10P_SPREAD = 0.50;

    WattTraderNames()
        : SmallDictionaryMatcher(make_names())
    {}
    static const WattTraderNames& instance(){
        static WattTraderNames names;
        return names;
    }
};

std::string technical_record_slug(int number){
    return number < 10
        ? "tr-0" + std::to_string(number)
        : "tr-" + std::to_string(number);
}


//  What stands right before the number. Of the long names only the part that is read well.
QStringList technical_record_prefixes(Language language){
    switch (language){
    case Language::English:
        return {"TR"};
    case Language::French:
    case Language::Italian:
    case Language::Spanish:
        return {"DT"};
    case Language::German:
        return {"TP"};
    case Language::Japanese:
        return {QString::fromUtf16(u"\u30ec\u30b3\u30fc\u30c9"), QString::fromUtf16(u"\u30ec\u30b3\u4e00\u30c9")};
    case Language::Korean:
        return {QString::fromUtf16(u"\ub808\ucf54\ub4dc").normalized(QString::NormalizationForm_KC)};
    case Language::ChineseSimplified:
        return {QString::fromUtf16(u"\u8bb0\u5f55")};
    case Language::ChineseTraditional:
        return {QString::fromUtf16(u"\u7d00\u9304")};
    default:
        return {};
    }
}

//  -1 if it is no digit. "doubt" is raised for a letter that looks like one.
int to_digit(QChar ch, int& doubt){
    if (ch.unicode() >= '0' && ch.unicode() <= '9'){
        return ch.unicode() - '0';
    }
    switch (ch.unicode()){
    case 'O':
    case 'o':
    case 'Q':
        doubt++;
        return 0;
    case 'I':
    case 'l':
    case '|':
        doubt++;
        return 1;
    default:
        return -1;
    }
}

}



std::shared_ptr<const StringSelectDatabase> WattTraderItems_Database(){
    static const std::shared_ptr<const StringSelectDatabase> DATABASE = []{
        auto ret = std::make_shared<StringSelectDatabase>();
        for (const ItemEntry& item : ITEMS){
            ret->add_entry(StringSelectEntry(item.slug, item.name));
        }
        for (int c = 0; c < 100; c++){
            std::string number = (c < 10 ? "TR0" : "TR") + std::to_string(c);
            ret->add_entry(StringSelectEntry(technical_record_slug(c), number + " " + TECHNICAL_RECORDS[c]));
        }
        return ret;
    }();
    return DATABASE;
}

const LanguageSet& watt_trader_languages(){
    return WattTraderNames::instance().languages();
}


int parse_technical_record(Language language, const std::string& text){
    //  KC turns full-width digits into the usual ones.
    QString line = QString::fromStdString(text).normalized(QString::NormalizationForm_KC);
    for (const QString& prefix : technical_record_prefixes(language)){
        qsizetype pos = line.indexOf(prefix);
        if (pos < 0){
            continue;
        }
        pos += prefix.size();
        while (pos < line.size() && line[pos].isSpace()){
            pos++;
        }
        if (pos + 2 > line.size()){
            continue;
        }
        int doubt = 0;
        int tens = to_digit(line[pos], doubt);
        int ones = to_digit(line[pos + 1], doubt);
        if (tens < 0 || ones < 0 || doubt > 1){
            continue;
        }
        //  A third digit: this is something else.
        if (pos + 2 < line.size() && line[pos + 2].isDigit()){
            continue;
        }
        return tens * 10 + ones;
    }
    return -1;
}

std::string parse_watt_trader_item(Logger& logger, Language language, const std::vector<std::string>& readings){
    std::string slug;
    for (const std::string& text : readings){
        std::string current;
        int number = parse_technical_record(language, text);
        if (number >= 0){
            current = technical_record_slug(number);
        }else{
            OCR::StringMatchResult result = WattTraderNames::instance().match_substring(
                language, text, WattTraderNames::MAX_LOG10P_SPREAD
            );
            result.clear_beyond_log10p(WattTraderNames::MAX_LOG10P);
            if (result.results.size() != 1){
                continue;
            }
            current = result.results.begin()->second.token;
        }
        if (!slug.empty() && slug != current){
            logger.log("One name is read as two items: " + slug + " and " + current + ".", COLOR_RED);
            return "";
        }
        slug = std::move(current);
    }
    return slug;
}




class Test_WattTraderItems : public UnitTest{
public:
    Test_WattTraderItems()
        : UnitTest("PokemonSwSh::WattTraderItems")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        struct Record{
            Language language;
            const char* text;
            int number;
        };
        const Record RECORDS[] = {
            {Language::English,             "TR02 Flamethrower", 2},
            {Language::English,             "TR02", 2},
            {Language::English,             "TR02 Flamethrower  3,000", 2},
            {Language::English,             "TR O5 Ice Beam", 5},
            {Language::English,             "TR1l Psychic", 11},
            {Language::English,             "TROO Swords Dance", -1},
            {Language::English,             "TR0", -1},
            {Language::English,             "TR", -1},
            {Language::English,             "TR023", -1},
            {Language::English,             "TR0B Thunderbolt", -1},
            {Language::English,             "Timer Ball 50", -1},
            {Language::English,             "TM17 Light Screen", -1},
            {Language::French,              "DT55 Boutefeu", 55},
            {Language::Italian,             "DT55", 55},
            {Language::Spanish,             "DT99 Plancha Corporal", 99},
            {Language::German,              "TP71 Bl\u00e4ttersturm", 71},
            {Language::Japanese,            "\u308f\u3056\u30ec\u30b3\u30fc\u30c9\uff10\uff12", 2},
            {Language::Japanese,            "\u308f\u3056\u30ec\u30b3\u30fc\u30c972", 72},
            {Language::Korean,              "\uae30\uc220\ub808\ucf54\ub4dc33", 33},
            {Language::ChineseSimplified,   "\u62db\u5f0f\u8bb0\u5f5584", 84},
            {Language::ChineseTraditional,  "\u62db\u5f0f\u7d00\u930410", 10},
        };
        for (const Record& item : RECORDS){
            TEST_RESULT_COMPONENT_EQUAL_STR(parse_technical_record(item.language, item.text), item.number, item.text);
        }

        //  Every name in every language is that item and no other.
        JsonObject names = make_names();
        size_t count = 0;
        for (const auto& language : names){
            Language code = language_code_to_enum(language.first);
            TEST_RESULT_COMPONENT_EQUAL_STR(watt_trader_languages()[code], true, language.first);
            for (const auto& item : language.second.to_object_throw()){
                for (const JsonValue& name : item.second.to_array_throw()){
                    std::string slug = parse_watt_trader_item(logger, code, {name.to_string_throw()});
                    TEST_RESULT_COMPONENT_EQUAL_STR(slug, item.first, name.to_string_throw());
                    count++;
                }
            }
        }
        TEST_RESULT_EQUAL_STR(count >= 9 * 28, true);

        //  Everything on the list can be found by its name.
        for (const StringSelectEntry& item : WattTraderItems_Database()->case_list()){
            std::string slug = parse_watt_trader_item(logger, Language::English, {item.display_name + "  1,000"});
            TEST_RESULT_COMPONENT_EQUAL_STR(slug, item.slug, item.display_name);
        }

        using List = std::vector<std::string>;
        auto parse = [&](const List& readings){
            return parse_watt_trader_item(logger, Language::English, readings);
        };
        TEST_RESULT_EQUAL_STR(parse(List{}), "");
        TEST_RESULT_EQUAL_STR(parse(List{"", "50"}), "");
        TEST_RESULT_EQUAL_STR(parse(List{"##", "Dream Bali"}), "dream-ball");
        TEST_RESULT_EQUAL_STR(parse(List{"TR02 Flamethrower", "TR02 F1amethrower"}), "tr-02");
        TEST_RESULT_EQUAL_STR(parse(List{"TR02 Flamethrower", "TR82 Flamethrower"}), "");
        TEST_RESULT_EQUAL_STR(parse(List{"Net Ball", "Nest Ball"}), "");
        //  Bad readings of the wrong colors must not count as a Ball.
        TEST_RESULT_EQUAL_STR(parse(List{"TR11 Psychic", "na11Pch", "TR11 Psychic"}), "tr-11");
        TEST_RESULT_EQUAL_STR(parse(List{"TR11 PSyCHICW 5000", "anma11aa wb", "11"}), "tr-11");
        TEST_RESULT_EQUAL_STR(parse(List{"Exp. Candy XL", "Potion"}), "");
        return true;
    }
};

void add_tests_WattTraderItems(UnitTestDatabase& database){
    database.add<Test_WattTraderItems>();
}


}
}
}
