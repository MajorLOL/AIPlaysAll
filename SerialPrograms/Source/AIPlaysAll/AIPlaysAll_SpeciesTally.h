/*  AIPlaysAll Species Tally
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Counts the encounters of a shiny hunt per species: the name in the foe's HP
 *  box, as soon as the battle menu shows. On only when the game language is
 *  set, since reading the name needs it. The counts are shown on the program's
 *  page and written to the log after each encounter.
 *
 *  Here too: for which species a shiny hunt stops (AIPlaysAll_ShinyFilter.h),
 *  since that needs the names. AIPlaysAll_WildHunt.h uses it.
 *
 *  Each game reads the name in its own way: PokemonFRLG_SpeciesTally.h and
 *  PokemonRSE_WildHunt.h.
 *
 *  On mGBA the species comes from the game's memory, with the nature, the IVs
 *  and the shiny value of each Pokemon (AIPlaysAll_Gen3Wild.h).
 *
 *  Experimental: not tried on a Switch yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_SpeciesTally_H
#define PokemonAutomation_AIPlaysAll_SpeciesTally_H

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/TextEditOption.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "AIPlaysAll_FrlgMemory.h"
#include "AIPlaysAll_ShinyFilter.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
    class ConsoleHandle;
}
namespace AIPlaysAll{


//  The counts as one line, the most seen first: "Pidgey 12, Rattata 9, not read 1".
std::string species_tally_text(const std::map<std::string, uint64_t>& counts, uint64_t not_read);


//  The Pokemon of the battle on screen. Empty texts: not read.
struct SpeciesSeen{
    std::string slug;
    std::string name;       //  as it is shown
    std::optional<FrlgMemory::PartyMon> memory;     //  only on mGBA
};


class SpeciesTallyOption : public GroupOption{
public:
    //  "game": as in HuntLog ("PokemonFRLG"). "languages": those that
    //  read_species() can read.
    SpeciesTallyOption(std::string game, const LanguageSet& languages);

    bool enabled() const;

    //  Whether some shinies are passed by.
    bool picks_species() const{ return STOP_FOR != StopFor::EVERY_SHINY; }

    //  At the start of a run: clears the counts. Throws a UserSetupError when a
    //  choice of species is made that cannot work.
    void start(NintendoSwitch::ConsoleHandle& console, NintendoSwitch::ProController& controller);

    //  Reads the species of the battle on screen and counts it. Nothing when
    //  counting is off and it is not on mGBA.
    SpeciesSeen count(NintendoSwitch::ConsoleHandle& console, NintendoSwitch::ProController& controller, bool shiny);

    //  Reads the species again, without counting it. Empty: not read.
    std::string read_again(NintendoSwitch::ConsoleHandle& console) const;

    //  Whether to stop for a shiny of this species (a slug, empty: not known).
    bool wants(const std::string& species) const;

public:
    OCR::LanguageOCROption LANGUAGE;
    StopForOption STOP_FOR;
    SpeciesTable SPECIES;
    TextEditOption COUNTS;
    TextEditOption DETAILS;

protected:
    //  The slug of the wild Pokemon whose box is on the screen. Empty: not read.
    virtual std::string read_species(NintendoSwitch::ConsoleHandle& console, Language language) const = 0;

private:
    const std::string m_game;
    std::map<std::string, uint64_t> m_counts;
    uint64_t m_not_read = 0;
    uint64_t m_total = 0;
    std::set<std::string> m_list;       //  of STOP_FOR
    uint32_t m_lowest = 65536;          //  the lowest shiny value of one that is not shiny
    uint64_t m_near = 0;                //  how many of those were below 16
};



}
}
#endif
