/*  Blender Berry Table
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <memory>
#include <utility>
#include "Pokemon/Resources/Pokemon_BerryNames.h"
#include "Pokemon/Resources/Pokemon_BerrySprites.h"
#include "PokemonRSE_BlenderBerryTable.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


const std::vector<std::string>& hoenn_berries(){
    static const std::vector<std::string> list{
        "cheri-berry", "chesto-berry", "pecha-berry", "rawst-berry", "aspear-berry", "leppa-berry", "oran-berry",
        "persim-berry", "lum-berry", "sitrus-berry", "figy-berry", "wiki-berry", "mago-berry", "aguav-berry",
        "iapapa-berry", "razz-berry", "bluk-berry", "nanab-berry", "wepear-berry", "pinap-berry", "pomeg-berry",
        "kelpsy-berry", "qualot-berry", "hondew-berry", "grepa-berry", "tamato-berry", "cornn-berry", "magost-berry",
        "rabuta-berry", "nomel-berry", "spelon-berry", "pamtre-berry", "watmel-berry", "durin-berry", "belue-berry",
        "liechi-berry", "ganlon-berry", "salac-berry", "petaya-berry", "apicot-berry", "lansat-berry", "starf-berry",
        "enigma-berry",
    };
    return list;
}
int hoenn_berry_number(const std::string& slug){
    const std::vector<std::string>& list = hoenn_berries();
    const auto iter = std::find(list.begin(), list.end(), slug);
    return iter == list.end() ? 0 : static_cast<int>(iter - list.begin()) + 1;
}


namespace{

const std::shared_ptr<const StringSelectDatabase>& berry_database(){
    static const std::shared_ptr<const StringSelectDatabase> database = []{
        StringSelectDatabase ret;
        for (const std::string& slug : hoenn_berries()){
            const std::string& name = Pokemon::get_berry_name(slug).display_name();
            const SpriteDatabase::Sprite* sprite = Pokemon::ALL_BERRY_SPRITES().get_nothrow(slug);
            ret.add_entry(sprite == nullptr
                ? StringSelectEntry(slug, name)
                : StringSelectEntry(slug, name, sprite->icon)
            );
        }
        return std::make_shared<const StringSelectDatabase>(std::move(ret));
    }();
    return database;
}

}


BlenderBerryRow::BlenderBerryRow(EditableTableOption& parent_table)
    : EditableTableRow(parent_table)
    , berry(berry_database(), LockMode::LOCK_WHILE_RUNNING, "cheri-berry")
    , times(LockMode::LOCK_WHILE_RUNNING, 1, 1, 999)
{
    PA_ADD_OPTION(berry);
    PA_ADD_OPTION(times);
}
std::unique_ptr<EditableTableRow> BlenderBerryRow::clone() const{
    std::unique_ptr<BlenderBerryRow> ret = std::make_unique<BlenderBerryRow>(parent());
    ret->berry.set_by_index(berry.index());
    ret->times.set(times);
    return ret;
}


BlenderBerryTable::BlenderBerryTable()
    : EditableTableOption_t<BlenderBerryRow>(
        "<b>Berries:</b><br>They are blended from top to bottom. A berry that is not in the bag is skipped.",
        LockMode::LOCK_WHILE_RUNNING,
        make_defaults()
    )
{}
std::vector<std::string> BlenderBerryTable::make_header() const{
    return std::vector<std::string>{
        "Berry",
        "Times",
    };
}
std::vector<std::unique_ptr<EditableTableRow>> BlenderBerryTable::make_defaults(){
    std::vector<std::unique_ptr<EditableTableRow>> ret;
    ret.emplace_back(std::make_unique<BlenderBerryRow>(*this));
    return ret;
}
std::vector<std::string> BlenderBerryTable::berries() const{
    std::vector<std::string> ret;
    for (const std::unique_ptr<BlenderBerryRow>& row : copy_snapshot()){
        ret.insert(ret.end(), row->times, row->berry.slug());
    }
    return ret;
}


}
}
}
