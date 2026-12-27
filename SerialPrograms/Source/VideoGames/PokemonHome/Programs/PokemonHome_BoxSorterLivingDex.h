/*  Home Box Sorter Living Dex
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonHome_BoxSorterLivingDex_H
#define PokemonAutomation_PokemonHome_BoxSorterLivingDex_H

#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/PathOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "Pokemon/Pokemon_CollectedPokemonInfo.h"
#include "Pokemon/Pokemon_Types.h"
#include "Pokemon/Pokemon_BoxCursor.h"
#include "PokemonHome_LivingDexReport.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonHome{
using namespace Pokemon;

// Throws ParseException with the file and entry location if the template is invalid.
void validate_living_dex_template(const JsonValue& json, const std::string& path);

class BoxSorterLivingDex_Descriptor : public SingleSwitchProgramDescriptor{
public:
    BoxSorterLivingDex_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class BoxSorterLivingDex : public SingleSwitchProgramInstance, public ConfigOption::Listener{
public:
    using Descriptor = BoxSorterLivingDex_Descriptor;
    ~BoxSorterLivingDex();
    BoxSorterLivingDex();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    enum class LivingDexStyle{
        SORTED_BY_FORMS,
        SORTED_BY_SPECIES,
        AJP_FINAL_FORM,
        AJP_FINAL_FORM_FORM,
        AJP_LIVING,
        AJP_LIVING_FORM,
        AJP_LIVING_FORM_LITE,
        POKEPC_FULLY_SORTED,
        POKEPC_FULLY_SORTED_MINIMAL,
        POKEPC_GROUPED_BALANCED,
        POKEPC_GROUPED_REGION,
        POKEPC_SORTED_SPECIES,
        POKEPC_SORTED_SPECIES_MINIMAL,
        POKEPC_SPECIES_FIRST,
        CUSTOM,
    };

    // Checks if the given pokemon is viable for the living dex entry. 
    // Currently the checks include: 
    // National Dex Id, Types (for regional forms), Gender (if no gender difference either is fine)
    // Shiny (if the user has selected to only include shinies in the living dex).
    // The rule itself is fits_living_dex_entry() (PokemonHome_LivingDexReport.h).
    bool is_viable_for_dex(const LivingDexEntry& entry, const CollectedPokemonInfo& pokemonInfo, const std::string& normalized_ot_name);

    virtual void on_config_value_changed(void* object) override;

    LivingDexFilter dex_filter(const std::string& normalized_ot_name) const;

    // Works out what is missing from boxes that were read, and writes it to the
    // log, the statistics and the files. `reject_boxes` are zero-based.
    LivingDexReport make_list(
        SingleSwitchProgramEnvironment& env, LivingDexListFiles& files,
        const std::vector<LivingDexEntry>& living_dex_order,
        const LivingDexSlots& living_dex_boxes_data, const LivingDexSlots& reject_boxes_data,
        std::vector<size_t> reject_boxes, const LivingDexFilter& filter
    );
    // The program when only the list is wanted: reads the boxes and moves nothing.
    void make_list_only(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context, size_t capacity,
        const std::vector<LivingDexEntry>& living_dex_order, const LivingDexFilter& filter
    );

    // Nothing is moved, and no reject boxes are needed.
    BooleanCheckBoxOption LIST_ONLY;

    // Working boxes
    SimpleIntegerOption<uint16_t> LIVING_DEX_START_BOX;
    SimpleIntegerOption<uint16_t> REJECT_BOX_START;
    SimpleIntegerOption<uint16_t> REJECT_BOX_END;

    // Living dex style.
    EnumDropdownOption<LivingDexStyle> LIVING_DEX_STYLE;
    PathOption CUSTOM_DEX_FILE;

    // Dex filters
    BooleanCheckBoxOption SHINY_DEX;
    OCR::LanguageOCROption OT_NAME_LANGUAGE;
    StringOption OT_NAME;

    // What counts in the list of what is missing. The sorting does not look at it.
    GroupOption COUNTING;
    BooleanCheckBoxOption COUNT_GENDERS;
    BooleanCheckBoxOption COUNT_REGIONAL_FORMS;
    BooleanCheckBoxOption COUNT_GIGANTAMAX;
    BooleanCheckBoxOption COUNT_OTHER_FORMS;

    // Setup options
    StringOption OUTPUT_FILE;
    BooleanCheckBoxOption DRY_RUN;
    BooleanCheckBoxOption VERIFY_SORT;
    EventNotificationsOption NOTIFICATIONS;
};

}
}
}
#endif // PokemonAutomation_PokemonHome_BoxSorterLivingDex_H
