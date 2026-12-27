/*  Summary Report
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The nature and the IVs of a Pokemon that the player just got, from its
 *  summary. A console shows no IVs: they are worked out from the stats, so at a
 *  low level each is a range.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_SummaryReport_H
#define PokemonAutomation_PokemonFRLG_SummaryReport_H

#include <string>
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/Pokemon_AdvRng.h"

namespace PokemonAutomation{
    class EventNotificationOption;
    class UnitTestDatabase;
namespace NintendoSwitch{
    class SingleSwitchProgramEnvironment;
namespace PokemonFRLG{


//  Off until a language is chosen.
class SummaryReportOption : public OCR::LanguageOCROption{
public:
    SummaryReportOption();

    //  For a shiny whose summary is open on the first page. Sends its nature
    //  and IVs, and goes back to that page. Never fails: what is not read is
    //  left out.
    void send(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        EventNotificationOption& notification
    ) const;
};

//  "HP 12, Attack 3 to 9, Defense ?, ...". Of a Pokemon without EVs. Empty: the
//  species or the level was not read.
std::string ivs_text(const Pokemon::AdvObservedPokemon& pokemon);

void add_tests_SummaryReport(UnitTestDatabase& database);



}
}
}
#endif
