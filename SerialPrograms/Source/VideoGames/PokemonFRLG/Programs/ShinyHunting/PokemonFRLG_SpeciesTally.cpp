/*  Species Tally
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <vector>
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "Pokemon/Resources/Pokemon_PokemonNames.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_WildEncounterReader.h"
#include "PokemonFRLG_SpeciesTally.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


std::string species_tally_text(const std::map<std::string, uint64_t>& counts, uint64_t not_read){
    std::vector<std::pair<std::string, uint64_t>> items(counts.begin(), counts.end());
    std::stable_sort(items.begin(), items.end(), [](const auto& x, const auto& y){
        return x.second > y.second;
    });
    std::string text;
    for (const auto& item : items){
        text += (text.empty() ? "" : ", ") + item.first + " " + std::to_string(item.second);
    }
    if (not_read > 0){
        text += (text.empty() ? "" : ", ") + std::string("not read ") + std::to_string(not_read);
    }
    return text.empty() ? "-" : text;
}


SpeciesTallyOption::SpeciesTallyOption()
    : GroupOption("Encounters per Species (experimental)", LockMode::LOCK_WHILE_RUNNING)
    , LANGUAGE(
        "<b>Game Language:</b><br>"
        "Set it to count the encounters per species: the program reads the name in the foe's box after each battle starts. "
        "Leave it on None to count only the encounters.",
        Pokemon::PokemonNameReader::instance().languages(),
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , COUNTS(
        "<b>Seen this run:</b>",
        LockMode::READ_ONLY,
        "-", ""
    )
{
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_STATIC(COUNTS);
}

bool SpeciesTallyOption::enabled() const{
    return LANGUAGE != Language::None;
}

void SpeciesTallyOption::reset(){
    m_counts.clear();
    m_not_read = 0;
    m_total = 0;
    COUNTS.set("-");
}

std::string SpeciesTallyOption::count(ConsoleHandle& console, bool shiny){
    if (!enabled()){
        return std::string();
    }
    WildEncounterReader reader(COLOR_RED);
    VideoOverlaySet overlays(console.overlay());
    reader.make_overlays(overlays);
    VideoSnapshot screen = console.video().snapshot();
    PokemonFRLG_WildEncounter encounter = reader.read_encounter(console.logger(), LANGUAGE, screen, {});

    std::string name;
    if (!encounter.name.empty()){
        const Pokemon::PokemonNames* names = Pokemon::get_pokemon_name_nothrow(encounter.name);
        name = names != nullptr ? names->display_name() : encounter.name;
        m_counts[name]++;
    }else{
        m_not_read++;
    }
    m_total++;

    std::string text = species_tally_text(m_counts, m_not_read);
    COUNTS.set(text);
    console.log(
        "Encounter " + std::to_string(m_total) + ": "
        + (name.empty() ? std::string("species not read") : (shiny ? "shiny " : "") + name)
        + ". So far: " + text
    );
    return name;
}



}
}
}
