/*  Goals and Catches
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/PersistentSettings.h"
#include "Pokemon/Pokemon_Strings.h"
#include "PokemonFRLG_GoalsAndCatches.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


std::map<std::string, AIPlaysAll::CaughtSpecies> story_catches(const JsonValue& options){
    std::map<std::string, AIPlaysAll::CaughtSpecies> ret;
    const JsonObject* object = options.to_object();
    const JsonArray* table = object == nullptr ? nullptr : object->get_array("COLLECTION");
    if (table == nullptr){
        return ret;
    }
    for (const JsonValue& item : *table){
        const JsonObject* row = item.to_object();
        const std::string* slug = row == nullptr ? nullptr : row->get_string("slug");
        if (slug != nullptr && !slug->empty()){
            ret[*slug] = {
                (int)std::clamp<int64_t>(row->get_integer_default("caught", 0), 0, 9999),
                (int)std::clamp<int64_t>(row->get_integer_default("shiny", 0), 0, 9999),
            };
        }
    }
    return ret;
}


GoalsAndCatches_Descriptor::GoalsAndCatches_Descriptor()
    : OptionsPanelDescriptor(
        "PokemonFRLG:GoalsAndCatches",
        Pokemon::STRING_POKEMON + " FRLG", "Goals and Catches",
        "",
        "What the programs met and caught, and the shinies you still want.",
        PanelQualityStanding::EXPERIMENTAL,
        false
    )
{}

GoalsAndCatches::GoalsAndCatches()
    : HuntOverviewPanel("PokemonFRLG", []{
        const JsonValue* options = PERSISTENT_SETTINGS().panels.get_value("PokemonFRLG:AutoStory");
        return options == nullptr ? std::map<std::string, AIPlaysAll::CaughtSpecies>() : story_catches(*options);
    }())
{}



namespace{

class Test_GoalsAndCatches : public UnitTest{
public:
    Test_GoalsAndCatches()
        : UnitTest("PokemonFRLG::GoalsAndCatches")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const std::map<std::string, AIPlaysAll::CaughtSpecies> seen = story_catches(parse_json(
            "{\"COLLECTION\": [{\"slug\": \"pidgey\", \"caught\": 2, \"shiny\": 1}, {\"slug\": \"abra\"}, 7, {\"caught\": 3}]}"
        ));
        if (seen.size() != 2 || seen.at("pidgey").caught != 2 || seen.at("pidgey").shiny != 1 || seen.at("abra").caught != 0){
            return "The catches of the Auto Story came out different: " + std::to_string(seen.size());
        }
        for (const char* text : {"{}", "[]", "{\"COLLECTION\": 3}"}){
            if (!story_catches(parse_json(text)).empty()){
                return std::string("Catches in ") + text;
            }
        }
        return true;
    }
};

}

void add_tests_GoalsAndCatches(UnitTestDatabase& database){
    database.add<Test_GoalsAndCatches>();
}


}
}
}
