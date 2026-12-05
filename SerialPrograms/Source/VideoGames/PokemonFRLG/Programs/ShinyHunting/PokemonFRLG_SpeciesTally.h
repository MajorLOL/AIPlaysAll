/*  Species Tally
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Counts the encounters of a shiny hunt per species: the name in the foe's HP
 *  box, read with Pokemon Automation's WildEncounterReader, as soon as the
 *  battle menu shows. On only when the game language is set, since reading the
 *  name needs it. The counts are shown on the program's page and written to the
 *  log after each encounter.
 *
 *  Experimental: not tried on a Switch yet.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_SpeciesTally_H
#define PokemonAutomation_PokemonFRLG_SpeciesTally_H

#include <cstdint>
#include <map>
#include <string>
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/TextEditOption.h"
#include "CommonTools/Options/LanguageOCROption.h"

namespace PokemonAutomation{
namespace NintendoSwitch{

class ConsoleHandle;

namespace PokemonFRLG{


//  The counts as one line, the most seen first: "Pidgey 12, Rattata 9, not read 1".
std::string species_tally_text(const std::map<std::string, uint64_t>& counts, uint64_t not_read);


class SpeciesTallyOption : public GroupOption{
public:
    SpeciesTallyOption();

    bool enabled() const;

    //  Clears the counts, at the start of a run.
    void reset();

    //  Reads the species of the battle on screen and counts it. Returns its name,
    //  or an empty string when it was not read or counting is off.
    std::string count(ConsoleHandle& console, bool shiny);

public:
    OCR::LanguageOCROption LANGUAGE;
    TextEditOption COUNTS;

private:
    std::map<std::string, uint64_t> m_counts;
    uint64_t m_not_read = 0;
    uint64_t m_total = 0;
};



}
}
}
#endif
