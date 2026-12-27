/*  Blender Berry Table
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Which berries to blend, in which order.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_BlenderBerryTable_H
#define PokemonAutomation_PokemonRSE_BlenderBerryTable_H

#include <string>
#include <vector>
#include "Common/Cpp/Options/EditableTableOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "CommonTools/Options/StringSelectOption.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


//  The berries of Ruby, Sapphire and Emerald ("cheri-berry"), in the order of the bag.
const std::vector<std::string>& hoenn_berries();
//  Its number in the bag, from 1. 0: no such berry.
int hoenn_berry_number(const std::string& slug);


class BlenderBerryRow : public EditableTableRow{
public:
    BlenderBerryRow(EditableTableOption& parent_table);
    virtual std::unique_ptr<EditableTableRow> clone() const override;

public:
    StringSelectCell berry;
    SimpleIntegerCell<uint16_t> times;
};


class BlenderBerryTable : public EditableTableOption_t<BlenderBerryRow>{
public:
    BlenderBerryTable();
    virtual std::vector<std::string> make_header() const override;

    //  One entry for each time to blend.
    std::vector<std::string> berries() const;

private:
    std::vector<std::unique_ptr<EditableTableRow>> make_defaults();
};


}
}
}
#endif
