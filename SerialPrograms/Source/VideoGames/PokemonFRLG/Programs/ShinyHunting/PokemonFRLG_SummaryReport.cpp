/*  Summary Report
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <utility>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "Pokemon/Resources/Pokemon_PokemonNames.h"
#include "VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngNavigation.h"
#include "VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngStatsDatabase.h"
#include "VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_SidSearch.h"
#include "PokemonFRLG_SummaryReport.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace Pokemon;


SummaryReportOption::SummaryReportOption()
    : OCR::LanguageOCROption(
        "<b>Nature and IVs of the shiny (experimental), game language:</b><br>"
        "The program reads the summary of the shiny it found and sends its nature and IVs. The game shows no IVs: they "
        "are worked out from the stats, so at a low level each one is a range. None: it does not look.",
        PokemonNameReader::instance().languages(),
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
{}

void SummaryReportOption::send(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    EventNotificationOption& notification
) const{
    if (*this == Language::None){
        return;
    }
    std::vector<std::pair<std::string, std::string>> messages;
    try{
        const AdvObservedPokemon pokemon = read_summary(env.console, context, *this);
        const PokemonNames* name = get_pokemon_name_nothrow(pokemon.species);
        if (name != nullptr){
            messages.emplace_back("Pokémon:", name->display_name());
        }
        if (pokemon.nature != AdvNature::Any){
            messages.emplace_back("Nature:", nature_to_string(pokemon.nature));
        }
        const std::string ivs = ivs_text(pokemon);
        if (!ivs.empty()){
            messages.emplace_back("IVs (from its stats at level " + std::to_string(pokemon.level[0]) + "):", ivs);
        }
    }catch (OperationFailedException& e){
        //  The shiny is there: that is what counts.
        env.log("The summary of the shiny was not read: " + e.message(), COLOR_RED);
    }

    for (const auto& message : messages){
        env.log(message.first + " " + message.second, COLOR_BLUE);
    }
    if (messages.empty()){
        env.log("The nature and the IVs of the shiny were not read.", COLOR_ORANGE);
    }else{
        send_program_notification(
            env, notification, COLOR_YELLOW,
            "The nature and IVs of the shiny", messages, "",
            env.console.video().snapshot(), true
        );
    }

    //  Back to the first page, which has the shiny symbol.
    pbf_press_dpad(context, DPAD_LEFT, 200ms, 1800ms);
    context.wait_for_all_requests();
}

std::string ivs_text(const AdvObservedPokemon& pokemon){
    const RngStats* species = frlg_rng_stats().get_nothrow(pokemon.species);
    if (species == nullptr || pokemon.nature == AdvNature::Any || pokemon.level.empty() || pokemon.stats.empty()){
        return "";
    }
    const IvRanges ivs = ivs_from_stats(species->base_stats, pokemon.nature, {{pokemon.level[0], pokemon.stats[0]}});

    std::string ret;
    size_t known = 0;
    auto add = [&](const char* stat, const IvRange& range){
        ret += ret.empty() ? "" : ", ";
        ret += stat;
        if (range.low < 0){
            ret += " ?";
            return;
        }
        known++;
        ret += " " + std::to_string(range.low);
        if (range.high != range.low){
            ret += " to " + std::to_string(range.high);
        }
    };
    add("HP", ivs.hp);
    add("Attack", ivs.attack);
    add("Defense", ivs.defense);
    add("Sp. Atk", ivs.spatk);
    add("Sp. Def", ivs.spdef);
    add("Speed", ivs.speed);
    //  One or two that fit by chance say that the level or the nature is wrong.
    return known >= 3 ? ret : "";
}



namespace{

class Test_SummaryReport : public UnitTest{
public:
    Test_SummaryReport()
        : UnitTest("PokemonFRLG::SummaryReport - IVs from the stats")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        auto pokemon = [](const char* species, AdvNature nature, uint8_t level, const StatReads& stats){
            return AdvObservedPokemon{
                species, AdvGender::Any, nature, AdvAbility::Any, {level}, {stats}, {EVs()}, AdvShinyType::Any
            };
        };

        //  Worked out by hand. Lapras: 130 / 85 / 80 / 85 / 95 / 60.
        //  Level 25, Modest, all IVs 31 but the Attack 0.
        const std::string lapras = ivs_text(pokemon("lapras", AdvNature::Modest, 25, {107, 42, 52, 60, 60, 42}));
        const std::string expected =
            "HP 28 to 31, Attack 0 to 1, Defense 28 to 31, Sp. Atk 30 to 31, Sp. Def 30 to 31, Speed 28 to 31";
        if (lapras != expected){
            return "Lapras: " + lapras;
        }
        //  One stat that was not read is only one that is not known.
        const std::string hidden = ivs_text(pokemon("lapras", AdvNature::Modest, 25, {107, 0, 52, 60, 60, 42}));
        if (hidden.find("Attack ?, Defense 28 to 31") == std::string::npos){
            return "Without the Attack: " + hidden;
        }
        //  The wrong level: nothing rather than nonsense.
        const std::string wrong = ivs_text(pokemon("lapras", AdvNature::Modest, 5, {107, 42, 52, 60, 60, 42}));
        if (!wrong.empty()){
            return "The wrong level: " + wrong;
        }
        if (!ivs_text(pokemon("", AdvNature::Modest, 25, {107, 42, 52, 60, 60, 42})).empty()){
            return std::string("IVs without a species.");
        }
        return true;
    }
};

}

void add_tests_SummaryReport(UnitTestDatabase& database){
    database.add<Test_SummaryReport>();
}



}
}
}
