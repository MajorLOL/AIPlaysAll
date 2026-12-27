/*  Species Tally
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/PrettyPrint.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "Pokemon/Resources/Pokemon_PokemonNames.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_WildEncounterReader.h"
#include "AIPlaysAll/AIPlaysAll_Gen3Wild.h"
#include "AIPlaysAll/AIPlaysAll_HuntLog.h"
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
    , SPECIES("<b>Species:</b>", LockMode::LOCK_WHILE_RUNNING)
    , COUNTS(
        "<b>Seen this run:</b>",
        LockMode::READ_ONLY,
        "-", ""
    )
    , DETAILS(
        "<b>Nature, IVs and shiny value (only on mGBA):</b><br>A console does not show them in a wild battle.",
        LockMode::READ_ONLY,
        "-", ""
    )
{
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(STOP_FOR);
    PA_ADD_OPTION(SPECIES);
    PA_ADD_STATIC(COUNTS);
    PA_ADD_STATIC(DETAILS);
}

bool SpeciesTallyOption::enabled() const{
    return LANGUAGE != Language::None;
}

void SpeciesTallyOption::start(ConsoleHandle& console, ProController& controller){
    m_counts.clear();
    m_not_read = 0;
    m_total = 0;
    m_lowest = 65536;
    m_near = 0;
    COUNTS.set("-");
    DETAILS.set("-");

    m_list.clear();
    if (!picks_species()){
        return;
    }
    const bool wishes = STOP_FOR == AIPlaysAll::StopFor::WISHES;
    m_list = wishes ? AIPlaysAll::HuntLog::instance().wishes("PokemonFRLG") : SPECIES.species();
    if (!enabled() && !AIPlaysAll::can_read_gen3_memory(controller)){
        throw UserSetupError(
            console,
            "Set the game language under \"Encounters per Species\": without it the program cannot see which shinies to pass by."
        );
    }
    if (m_list.empty()){
        throw UserSetupError(
            console,
            wishes
                ? "The wish list is empty. Fill it in Goals and Catches, or set \"Stop for\" to \"Every shiny\"."
                : "The list of species is empty. Add the species, or set \"Stop for\" to \"Every shiny\"."
        );
    }
}

bool SpeciesTallyOption::wants(const std::string& species) const{
    return AIPlaysAll::shiny_is_wanted(STOP_FOR, m_list, species);
}

std::string SpeciesTallyOption::read_again(ConsoleHandle& console) const{
    if (!enabled()){
        return std::string();
    }
    WildEncounterReader reader(COLOR_RED);
    VideoOverlaySet overlays(console.overlay());
    reader.make_overlays(overlays);
    VideoSnapshot screen = console.video().snapshot();
    return reader.read_encounter(console.logger(), LANGUAGE, screen, {}).name;
}

SpeciesSeen SpeciesTallyOption::count(ConsoleHandle& console, ProController& controller, bool shiny){
    SpeciesSeen seen;
    seen.memory = AIPlaysAll::read_gen3_opponent(console.logger(), controller);
    if (seen.memory){
        seen.slug = AIPlaysAll::FrlgMemory::species_slug(seen.memory->national);
    }
    if (seen.slug.empty()){
        if (!enabled()){
            return seen;
        }
        seen.slug = read_again(console);
    }

    if (!seen.slug.empty()){
        const Pokemon::PokemonNames* names = Pokemon::get_pokemon_name_nothrow(seen.slug);
        seen.name = names != nullptr ? names->display_name() : seen.slug;
        m_counts[seen.name]++;
    }else{
        m_not_read++;
    }
    m_total++;

    std::string text = species_tally_text(m_counts, m_not_read);
    COUNTS.set(text);
    console.log(
        "Encounter " + std::to_string(m_total) + ": "
        + (seen.name.empty() ? std::string("species not read") : (shiny ? "shiny " : "") + seen.name)
        + ". So far: " + text
    );

    if (seen.memory){
        const uint32_t value = AIPlaysAll::gen3_shiny_value(*seen.memory);
        if (value >= 8){
            m_lowest = std::min(m_lowest, value);
            m_near += value < 16 ? 1 : 0;
        }
        DETAILS.set(
            seen.name + ": " + AIPlaysAll::gen3_details(*seen.memory) + ". " +
            (m_lowest > 65535
                ? std::string()
                : "Closest to a shiny in this run: " + tostr_u_commas(m_lowest) + " (below 8 is one). Below 16: " +
                  tostr_u_commas(m_near) + ".")
        );
    }
    return seen;
}


}
}
}
