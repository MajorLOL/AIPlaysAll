/*  AIPlaysAll Shiny Filter
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Which shinies a hunt stops for: every one (the default), only the species
 *  of a list, every species but those of a list, or only the species of the
 *  player's wish list (AIPlaysAll_HuntLog.h). A shiny whose species is not
 *  known for certain is always one to stop for.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ShinyFilter_H
#define PokemonAutomation_AIPlaysAll_ShinyFilter_H

#include <memory>
#include <set>
#include <string>
#include <vector>
#include "Common/Cpp/Options/EditableTableOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "CommonTools/Options/StringSelectOption.h"

namespace PokemonAutomation{
class UnitTestDatabase;
namespace AIPlaysAll{


enum class StopFor{
    EVERY_SHINY,
    LISTED,
    NOT_LISTED,
    WISHES,
};

//  Names that differ in one letter or sign, which the text reading can take
//  for each other ("nidorina" for "nidorino"). Empty: none.
std::string species_look_alike(const std::string& species);

//  Whether to stop for a shiny of this species (a slug; empty: not read).
//  "list": of LISTED and NOT_LISTED the table, of WISHES the wish list. A
//  look-alike of a wanted species is wanted too.
bool shiny_is_wanted(StopFor stop_for, const std::set<std::string>& list, const std::string& species);


//  The species of generations 1 to 3 as a list to choose from, by name.
const std::shared_ptr<const StringSelectDatabase>& gen3_species();


class SpeciesRow : public EditableTableRow, private ConfigOption::Listener{
public:
    ~SpeciesRow();
    SpeciesRow(EditableTableOption& parent_table);
    virtual std::unique_ptr<EditableTableRow> clone() const override;

    StringSelectCell SPECIES;

private:
    //  Another species is a change of the table too, for its listeners.
    virtual void on_config_value_changed(void* object) override;
};

class SpeciesTable : public EditableTableOption_t<SpeciesRow>{
public:
    //  "saved": as an option of the program it is on. Off: the owner of the
    //  table keeps the species somewhere else.
    SpeciesTable(std::string label, LockMode lock, bool saved = true);
    virtual std::vector<std::string> make_header() const override;

    std::set<std::string> species() const;
    void set_species(const std::set<std::string>& species);

    //  A row has another species.
    void row_changed(){ report_value_changed(this); }
};


class StopForOption : public EnumDropdownOption<StopFor>{
public:
    StopForOption();
};


void add_tests_ShinyFilter(UnitTestDatabase& database);


}
}
#endif
