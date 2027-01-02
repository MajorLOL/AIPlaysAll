/*  Home Box Sorter Living Dex
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <sstream>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Time.h"
#include "Common/Cpp/Strings/Unicode.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/StaticGlobals.h"
#include "CommonTools/StartupChecks/StartProgramChecks.h"
#include "CommonTools/OCR/OCR_StringNormalization.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Pokemon/Pokemon_BoxCursor.h"
#include "Pokemon/Pokemon_CollectedPokemonInfo.h"
#include "AIPlaysAll/AIPlaysAll_CollectionImport.h"
#include "PokemonHome_BoxNavigation.h"
#include "PokemonHome_BoxNavigator.h"
#include "PokemonHome_BoxSorterLivingDex.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonHome{
using namespace Pokemon;


BoxSorterLivingDex_Descriptor::BoxSorterLivingDex_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonHome:BoxSorterLivingDex",
        STRING_POKEMON + " Home", "Box Sorter Living Dex",
        "Programs/PokemonHome/BoxSorterLivingDex.html",
        "Arrange boxes of " + STRING_POKEMON + " into living dex order.",
        PanelQualityStanding::OFFICIAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct BoxSorterLivingDex_Descriptor::Stats : public StatsTracker{
    Stats()
        : pkmn(m_stats["Pokemon"])
        , empty(m_stats["Empty Slots"])
        , swaps(m_stats["Swaps"])
        , have(m_stats["Have"])
        , missing(m_stats["Missing"])
    {
        m_display_order.emplace_back(Stat("Pokemon"));
        m_display_order.emplace_back(Stat("Empty Slots"));
        m_display_order.emplace_back(Stat("Swaps"));
        m_display_order.emplace_back(Stat("Have", HIDDEN_IF_ZERO));
        m_display_order.emplace_back(Stat("Missing", HIDDEN_IF_ZERO));
    }
    //  How far the living dex is now. Adding it up over runs would say nothing,
    //  so it does not go in the file with the totals. These two are the last ones.
    virtual std::string to_str(PrintMode mode) const override{
        std::string str = StatsTracker::to_str(mode);
        if (mode == SAVE_TO_STATS_FILE){
            str = str.substr(0, std::min(str.find(" - Have: "), str.find(" - Missing: ")));
        }
        return str;
    }
    std::atomic<uint64_t>& pkmn;
    std::atomic<uint64_t>& empty;
    std::atomic<uint64_t>& swaps;
    std::atomic<uint64_t>& have;
    std::atomic<uint64_t>& missing;
};

std::unique_ptr<StatsTracker> BoxSorterLivingDex_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}

BoxSorterLivingDex::~BoxSorterLivingDex(){
    LIST_ONLY.remove_listener(*this);
    LIVING_DEX_STYLE.remove_listener(*this);
    OT_NAME_LANGUAGE.remove_listener(*this);
};

BoxSorterLivingDex::BoxSorterLivingDex()
    : LIST_ONLY(
        "<b>Only Make the List (experimental):</b><br>Look through the boxes and write down what is still missing. Nothing is moved. "
        "Any box may be open when you start, and no reject boxes are needed: "
        "if you keep " + STRING_POKEMON + " in other boxes too, set the reject box range to those and they count as well.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , LIVING_DEX_START_BOX(
        "<b>Living Dex Starting Box:</b><br>Box number where the living dex placement begins (1-indexed).",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, (uint16_t)MAX_HOME_BOXES
    )
    , REJECT_BOX_START(
        "<b>Reject Box Range Start:</b><br>First box of the range reserved for rejected or overflow " + STRING_POKEMON + ".",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, (uint16_t)MAX_HOME_BOXES
    )
    , REJECT_BOX_END(
        "<b>Reject Box Range End:</b><br>Last box of the range reserved for rejected or overflow " + STRING_POKEMON + ".",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, (uint16_t)MAX_HOME_BOXES
    )
    , LIVING_DEX_STYLE(
        "<b>Living Dex Style:</b><br>Please see the wiki for a detailed explanation of each style.",
        {
            {LivingDexStyle::SORTED_BY_FORMS, "sorted_by_forms", "Sorted by Forms"},
            {LivingDexStyle::SORTED_BY_SPECIES, "sorted_by_species", "Sorted by Species"},
            {LivingDexStyle::AJP_FINAL_FORM, "ajp_final_form", "AJP Final Form"},
            {LivingDexStyle::AJP_FINAL_FORM_FORM, "ajp_final_form_form", "AJP Final Form Form"},
            {LivingDexStyle::AJP_LIVING, "ajp_living", "AJP Living"},
            {LivingDexStyle::AJP_LIVING_FORM, "ajp_living_form", "AJP Living Form"},
            {LivingDexStyle::AJP_LIVING_FORM_LITE, "ajp_living_form_lite", "AJP Living Form Lite"},
            {LivingDexStyle::POKEPC_FULLY_SORTED, "pokepc_fully_sorted", "PokePC Fully Sorted"},
            {LivingDexStyle::POKEPC_FULLY_SORTED_MINIMAL, "pokepc_fully_sorted_minimal", "PokePC Fully Sorted (Minimal)"},
            {LivingDexStyle::POKEPC_GROUPED_BALANCED, "pokepc_grouped_balanced", "PokePC Grouped Balanced"},
            {LivingDexStyle::POKEPC_GROUPED_REGION, "pokepc_grouped_region", "PokePC Grouped by Region"},
            {LivingDexStyle::POKEPC_SORTED_SPECIES, "pokepc_sorted_species", "PokePC Sorted by Species"},
            {LivingDexStyle::POKEPC_SORTED_SPECIES_MINIMAL, "pokepc_sorted_species_minimal", "PokePC Sorted by Species (Minimal)"},
            {LivingDexStyle::POKEPC_SPECIES_FIRST, "pokepc_species_first", "PokePC Species First"},
            {LivingDexStyle::CUSTOM, "custom", "Custom"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        LivingDexStyle::SORTED_BY_FORMS
    )
    , CUSTOM_DEX_FILE(
        "<b>Custom Living Dex File:</b><br>Select a JSON template in the same format as the files in Resources/PokemonHome/DexTemplates.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "JSON Files (*.json)",
        "Select a living dex JSON file..."
    )
    , SHINY_DEX(
        "<b>Shiny Dex:</b><br>Enable or disable shiny dex mode.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , OT_NAME_LANGUAGE(
        "<b>OT Name Language:</b><br>Language of the OT name you are filtering for. "
        "If set to None, OT names will not be read.",
        LanguageSet{
            Language::English,
            Language::Japanese,
            Language::Spanish,
            Language::French,
            Language::German,
            Language::Italian,
            Language::Korean,
            Language::ChineseSimplified,
            Language::ChineseTraditional,
        },
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , OT_NAME(
        false,
        "<b>OT Name Filter:</b><br>Only keep pokemon with this OT name in the living dex. "
        "Leave blank to accept any OT name.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "Enter OT name here..."
    )
    , COUNTING(
        "What the List Counts",
        LockMode::LOCK_WHILE_RUNNING
    )
    , COUNT_GENDERS(
        "<b>Both Genders:</b><br>Where the male and the female look different, each counts. If unchecked, one of them is enough.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , COUNT_REGIONAL_FORMS(
        "<b>Regional Forms:</b><br>Alolan, Galarian, Hisuian and Paldean forms count. If unchecked, they are left out.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , COUNT_GIGANTAMAX(
        "<b>Gigantamax:</b><br>" + STRING_POKEMON + " that can Gigantamax count as forms of their own. If unchecked, they are left out.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , COUNT_OTHER_FORMS(
        "<b>Other Forms:</b><br>All other forms count, such as the letters of Unown. If unchecked, one form of each " + STRING_POKEMON + " is enough.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , OUTPUT_FILE(
          false,
          "<b>Output File:</b><br>Name of the list of what is missing: &lt;name&gt;-list.html, to open in a browser, and &lt;name&gt;-list.json, "
          "which remembers the last time. Use another name for each living dex that you keep.",
          LockMode::LOCK_WHILE_RUNNING,
          "living_dex_order",
          "living_dex_order"
    )
    , DRY_RUN(
          "<b>Dry Run:</b><br>Try the sorting out: make the list and the sorting plan, but move nothing. It needs the same boxes as the real sorting. "
          "The boxes as they are go to living_boxes_unsorted.json and reject_boxes_unsorted.json, and the plan to "
          "living_boxes_sorted.json and reject_boxes_sorted.json.",
          LockMode::LOCK_WHILE_RUNNING,
          false
    )
    , VERIFY_SORT(
        "<b>Verify Sort:</b><br>Rescan the sorted boxes and report any misplaced Pokémon.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , NOTIFICATIONS({
          &NOTIFICATION_PROGRAM_FINISH
    })
{
    PA_ADD_OPTION(LIST_ONLY);
    PA_ADD_OPTION(LIVING_DEX_START_BOX);
    PA_ADD_OPTION(REJECT_BOX_START);
    PA_ADD_OPTION(REJECT_BOX_END);
    PA_ADD_OPTION(LIVING_DEX_STYLE);
    PA_ADD_OPTION(CUSTOM_DEX_FILE);
    PA_ADD_OPTION(SHINY_DEX);
    PA_ADD_OPTION(OT_NAME_LANGUAGE);
    PA_ADD_OPTION(OT_NAME);
    COUNTING.add_option(COUNT_GENDERS, "GENDERS");
    COUNTING.add_option(COUNT_REGIONAL_FORMS, "REGIONAL_FORMS");
    COUNTING.add_option(COUNT_GIGANTAMAX, "GIGANTAMAX");
    COUNTING.add_option(COUNT_OTHER_FORMS, "OTHER_FORMS");
    PA_ADD_OPTION(COUNTING);
    PA_ADD_OPTION(OUTPUT_FILE);
    PA_ADD_OPTION(DRY_RUN);
    if (STATIC_GLOBALS.DEVELOPER_MODE){
        PA_ADD_OPTION(VERIFY_SORT);
    }
    PA_ADD_OPTION(NOTIFICATIONS);

    BoxSorterLivingDex::on_config_value_changed(this);

    LIST_ONLY.add_listener(*this);
    LIVING_DEX_STYLE.add_listener(*this);
    OT_NAME_LANGUAGE.add_listener(*this);
}

void BoxSorterLivingDex::on_config_value_changed(void* object){
    CUSTOM_DEX_FILE.set_visibility(
        LIVING_DEX_STYLE == LivingDexStyle::CUSTOM ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN
    );
    if (OT_NAME_LANGUAGE == Language::None){
        OT_NAME.set_visibility(ConfigOptionState::HIDDEN);
    }else{
        OT_NAME.set_visibility(ConfigOptionState::ENABLED);
    }
    //  Nothing is moved then, so there is no sorting to try out.
    DRY_RUN.set_visibility(LIST_ONLY ? ConfigOptionState::DISABLED : ConfigOptionState::ENABLED);
}

void validate_living_dex_template(const JsonValue& json, const std::string& path){
    const JsonArray* entries = json.to_array();
    if (entries == nullptr){
        throw ParseException(path + ": Expected a JSON array of living dex entries. Check the JSON syntax and outer square brackets.");
    }
    if (entries->empty()){
        throw ParseException(path + ": The living dex template must contain at least one entry.");
    }
    if (entries->size() > MAX_HOME_BOXES * 30){
        throw ParseException(path + ": The living dex template exceeds HOME's capacity of " + std::to_string(MAX_HOME_BOXES * 30) + " slots.");
    }

    for (size_t i = 0; i < entries->size(); i++){
        const std::string location = path + " (entry " + std::to_string(i + 1) + ")";
        const JsonObject& obj = (*entries)[i].to_object_throw(location);
        auto field = [&](const char* key, JsonType expected_type) -> const JsonValue&{
            const JsonValue& value = obj.get_value_throw(key, location);
            if (value.type() != expected_type){
                throw JsonParseException(location, key, expected_type, value.type());
            }
            return value;
        };
        const std::string& species = field("species_slug", JsonType::STRING).to_string_throw();
        const std::string& form = field("form_slug", JsonType::STRING).to_string_throw();
        const std::string& slug = field("slug", JsonType::STRING).to_string_throw();
        const int64_t nat_id = field("natID", JsonType::INTEGER).to_integer_throw();
        const std::string& primary = field("primaryType", JsonType::STRING).to_string_throw();
        const bool gender_difference = field("has_gender_difference", JsonType::BOOLEAN).to_boolean_throw();
        if (nat_id < 0 || nat_id > std::numeric_limits<uint16_t>::max()){
            throw ParseException(location + ": 'natID' must be an integer from 1 to 65535, or 0 for an empty slot.");
        }

        PokemonType secondary_type = PokemonType::NONE;
        const JsonValue* secondary = obj.get_value("secondaryType");
        if (secondary != nullptr && !secondary->is_null()){
            const std::string& type = field("secondaryType", JsonType::STRING).to_string_throw();
            secondary_type = POKEMON_TYPE_SLUGS().get_enum(type, PokemonType::NONE);
            if (secondary_type == PokemonType::NONE && type != "none"){
                throw ParseException(location + ": Unknown 'secondaryType': '" + type + "'. Use a lowercase Pokemon type, or null/\"none\" for no secondary type.");
            }
        }

        // Bundled templates reserve empty slots with this placeholder entry.
        if (nat_id == 0){
            if (species != "empty" || !form.empty() || !slug.empty() || !primary.empty()
                || secondary_type != PokemonType::NONE || gender_difference
            ){
                throw ParseException(location + ": An empty slot (natID 0) requires species_slug \"empty\", empty form_slug/slug/primaryType, no secondary type, and has_gender_difference false.");
            }
            continue;
        }

        for (const char* key : {"species_slug", "form_slug", "slug"}){
            if (obj.get_string_throw(key, location).find_first_not_of(" \t\r\n") == std::string::npos){
                throw ParseException(location + ": '" + key + "' must not be blank. Use \"none\" for a Pokemon with no special form.");
            }
        }
        if (POKEMON_TYPE_SLUGS().get_enum(primary, PokemonType::NONE) == PokemonType::NONE){
            throw ParseException(location + ": Unknown 'primaryType': '" + primary + "'. Use a lowercase Pokemon type such as \"normal\" or \"grass\".");
        }
        if (gender_difference && !slug.ends_with("-male") && !slug.ends_with("-female")){
            throw ParseException(location + ": When 'has_gender_difference' is true, 'slug' must end with \"-male\" or \"-female\".");
        }
    }
}

bool BoxSorterLivingDex::is_viable_for_dex(
    const LivingDexEntry& entry, 
    const CollectedPokemonInfo& pokemonInfo, 
    const std::string& normalized_ot_name
){
    return fits_living_dex_entry(entry, pokemonInfo, dex_filter(normalized_ot_name));
}

LivingDexFilter BoxSorterLivingDex::dex_filter(const std::string& normalized_ot_name) const{
    //  A blank name accepts any, as the option says.
    return {SHINY_DEX, OT_NAME_LANGUAGE != Language::None && !normalized_ot_name.empty(), normalized_ot_name};
}

LivingDexReport BoxSorterLivingDex::make_list(
    SingleSwitchProgramEnvironment& env, LivingDexListFiles& files,
    const std::vector<LivingDexEntry>& living_dex_order,
    const LivingDexSlots& living_dex_boxes_data, const LivingDexSlots& reject_boxes_data,
    std::vector<size_t> reject_boxes, const LivingDexFilter& filter
){
    //  The one bundled template with all forms.
    std::vector<LivingDexEntry> known_entries;
    const std::string known_path = RESOURCE_PATH() + "PokemonHome/DexTemplates/living_dex_by_forms.json";
    try{
        known_entries = read_living_dex_template(load_json_file(known_path), known_path);
    }catch (const FileException& e){
        env.log_warning(e.message());
    }catch (const ParseException& e){
        env.log_warning(e.message());
    }

    LivingDexListInfo info;
    info.style = LIVING_DEX_STYLE.database().find(LIVING_DEX_STYLE.current_value())->display;
    info.made = current_time_to_str().substr(0, 16);
    info.filter = filter;
    info.counting = {COUNT_GENDERS, COUNT_REGIONAL_FORMS, COUNT_GIGANTAMAX, COUNT_OTHER_FORMS};

    LivingDexReport report = make_living_dex_report({
        living_dex_order, known_entries, living_dex_boxes_data, reject_boxes_data,
        (size_t)LIVING_DEX_START_BOX - 1, std::move(reject_boxes), filter, info.counting
    });
    files.write(report, info, living_dex_order);

    BoxSorterLivingDex_Descriptor::Stats& stats = env.current_stats<BoxSorterLivingDex_Descriptor::Stats>();
    stats.pkmn = report.pokemon;
    stats.empty = report.empty_slots;
    stats.have = report.have;
    stats.missing = report.missing();
    env.update_stats();
    return report;
}

void BoxSorterLivingDex::make_list_only(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, size_t capacity,
    const std::vector<LivingDexEntry>& living_dex_order, const LivingDexFilter& filter
){
    const size_t first_box = LIVING_DEX_START_BOX - 1;
    const size_t box_count = (living_dex_order.size() + 29) / 30;
    if (first_box >= capacity){
        throw UserSetupError(env.logger(), "The living dex starts in box " + std::to_string(first_box + 1)
            + ", but HOME has " + std::to_string(capacity) + " boxes.");
    }
    if (first_box + box_count > capacity){
        env.log_warning("This living dex goes up to box " + std::to_string(first_box + box_count) + ", but HOME has "
            + std::to_string(capacity) + " boxes. Those are looked at; the list gives the places as if there were enough.");
    }

    const std::vector<SortingRule> sort_preferences({{SortingRuleType::NationalDexNo, false}});
    const LivingDexSlots living_dex_boxes_data = scan_box_range(
        env, context, first_box, std::min(box_count, capacity - first_box),
        sort_preferences, OT_NAME_LANGUAGE, Language::None
    );

    std::vector<size_t> reject_boxes = reject_boxes_to_look_at(
        first_box, box_count, REJECT_BOX_START - 1, REJECT_BOX_END - REJECT_BOX_START + 1, capacity
    );
    LivingDexSlots reject_boxes_data;
    for (size_t i = 0; i < reject_boxes.size();){
        //  One range before the living dex and one after it, at most.
        size_t count = 1;
        while (i + count < reject_boxes.size() && reject_boxes[i + count] == reject_boxes[i] + count){
            count++;
        }
        const LivingDexSlots range = scan_box_range(
            env, context, reject_boxes[i], count, sort_preferences, OT_NAME_LANGUAGE, Language::None
        );
        reject_boxes_data.insert(reject_boxes_data.end(), range.begin(), range.end());
        i += count;
    }

    LivingDexListFiles files(env.logger(), OUTPUT_FILE);
    const LivingDexReport report = make_list(
        env, files, living_dex_order, living_dex_boxes_data, reject_boxes_data, std::move(reject_boxes), filter
    );
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, "Living dex: " + living_dex_summary(report) + ".");
}

void BoxSorterLivingDex::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    StartProgramChecks::check_performance_class_wired_or_wireless(context);

    std::string path;
    
    switch (LIVING_DEX_STYLE){
        case LivingDexStyle::SORTED_BY_FORMS:
            path = RESOURCE_PATH() + "PokemonHome/DexTemplates/living_dex_by_forms.json";
            break;
        case LivingDexStyle::SORTED_BY_SPECIES:
            path = RESOURCE_PATH() + "PokemonHome/DexTemplates/living_dex_by_species.json";
            break;
        case LivingDexStyle::AJP_FINAL_FORM:
            path = RESOURCE_PATH() + "PokemonHome/DexTemplates/ajp_final_form.json";
            break;
        case LivingDexStyle::AJP_FINAL_FORM_FORM:
            path = RESOURCE_PATH() + "PokemonHome/DexTemplates/ajp_final_form_form.json";
            break;
        case LivingDexStyle::AJP_LIVING:
            path = RESOURCE_PATH() + "PokemonHome/DexTemplates/ajp_living.json";
            break;
        case LivingDexStyle::AJP_LIVING_FORM:
            path = RESOURCE_PATH() + "PokemonHome/DexTemplates/ajp_living_form.json";
            break;
        case LivingDexStyle::AJP_LIVING_FORM_LITE:
            path = RESOURCE_PATH() + "PokemonHome/DexTemplates/ajp_living_form_lite.json";
            break;
        case LivingDexStyle::POKEPC_FULLY_SORTED:
            path = RESOURCE_PATH() + "PokemonHome/DexTemplates/pokepc_fully_sorted.json";
            break;
        case LivingDexStyle::POKEPC_FULLY_SORTED_MINIMAL:
            path = RESOURCE_PATH() + "PokemonHome/DexTemplates/pokepc_fully_sorted_minimal.json";
            break;
        case LivingDexStyle::POKEPC_GROUPED_BALANCED:
            path = RESOURCE_PATH() + "PokemonHome/DexTemplates/pokepc_grouped_balanced.json";
            break;
        case LivingDexStyle::POKEPC_GROUPED_REGION:
            path = RESOURCE_PATH() + "PokemonHome/DexTemplates/pokepc_grouped_region.json";
            break;
        case LivingDexStyle::POKEPC_SORTED_SPECIES:
            path = RESOURCE_PATH() + "PokemonHome/DexTemplates/pokepc_sorted_species.json";
            break;
        case LivingDexStyle::POKEPC_SORTED_SPECIES_MINIMAL:
            path = RESOURCE_PATH() + "PokemonHome/DexTemplates/pokepc_sorted_species_minimal.json";
            break;
        case LivingDexStyle::POKEPC_SPECIES_FIRST:
            path = RESOURCE_PATH() + "PokemonHome/DexTemplates/pokepc_species_first.json";
            break;
        case LivingDexStyle::CUSTOM:
            path = CUSTOM_DEX_FILE;
            if (path.find_first_not_of(" \t\r\n") == std::string::npos){
                throw UserSetupError(env.logger(), "Select a Custom Living Dex File before starting the program.");
            }
            break;
        default:
            throw InternalProgramError(
                &env.logger(), PA_CURRENT_FUNCTION, "Invalid living dex style"
            );
    }
    
    JsonValue json;
    try{
        json = load_json_file(path);
        validate_living_dex_template(json, path);
    }catch (const FileException& e){
        throw UserSetupError(env.logger(), "Unable to read the living dex template. Check that the selected file exists and is readable.\n" + e.message());
    }catch (const ParseException& e){
        throw UserSetupError(env.logger(), "Invalid living dex template:\n" + e.message());
    }
    const std::vector<LivingDexEntry> living_dex_order = read_living_dex_template(json, path);

    std::string ot_name = static_cast<std::string>(OT_NAME);
    env.log_info("OT Name user input: " + ot_name);
    std::string ot_name_normalized = utf32_to_str(OCR::normalize_utf32(ot_name));
    env.log_info("OT Name normalized: " + ot_name_normalized);

    // TODO allow users to have rules for the "best" version of a pokemon to be kept in the living dex box
    // It would be nice to add OT as most users that care about living dex also like to have it with their OT
    // Sort preferences isn't really used as the json/options dictate the exact pokemon to be placed in each slot.
    const std::vector<SortingRule> sort_preferences(
        {
            { SortingRuleType::NationalDexNo, false }
        });

    BoxSorterLivingDex_Descriptor::Stats& stats = env.current_stats<BoxSorterLivingDex_Descriptor::Stats>();

    size_t living_dex_box_count = (size_t)std::ceil((double)living_dex_order.size() / 30);
    size_t living_dex_end = LIVING_DEX_START_BOX + living_dex_box_count - 1;

    if (REJECT_BOX_START > REJECT_BOX_END){
        throw UserSetupError(
            env.logger(),
            "ERROR: Reject box range is invalid, please ensure start is less than or equal to end."
        );
    }

    if (living_dex_end > MAX_HOME_BOXES && !LIST_ONLY){
        throw UserSetupError(
            env.logger(),
            "ERROR: Living dex boxes exceed max box count, please adjust box settings."
        );
    }

    if (LIVING_DEX_START_BOX <= REJECT_BOX_END && REJECT_BOX_START <= living_dex_end && !LIST_ONLY){
        throw UserSetupError(
            env.logger(),
            "ERROR: Living dex boxes overlap with reject boxes, please adjust box settings."
        );
    }

    exit_menus(env, context);
    switch_selection_mode(env, context, BoxSelectionMode::Normal);

    const BoxNumber start = read_current_box(env, context);
    if (LIST_ONLY){
        make_list_only(env, context, start.capacity, living_dex_order, dex_filter(ot_name_normalized));
        return;
    }
    if (start.number != LIVING_DEX_START_BOX){
        throw UserSetupError(env.logger(), "Open HOME box " + std::to_string(LIVING_DEX_START_BOX.current_value())
            + " before starting the Living Dex sorter. The current box is " + std::to_string(start.number) + ".");
    }
    if (living_dex_end > start.capacity || REJECT_BOX_END > start.capacity){
        throw UserSetupError(env.logger(), "The living dex and reject ranges must fit in the available HOME boxes.");
    }

    const size_t first_living_box = LIVING_DEX_START_BOX - 1;
    const size_t first_reject_box = REJECT_BOX_START - 1;
    const size_t reject_box_count = REJECT_BOX_END - REJECT_BOX_START + 1;
    auto living_dex_boxes_data = scan_box_range(
        env, context, first_living_box, living_dex_box_count,
        sort_preferences, OT_NAME_LANGUAGE, Language::None
    );
    auto reject_boxes_data = scan_box_range(
        env, context, first_reject_box, reject_box_count,
        sort_preferences, OT_NAME_LANGUAGE, Language::None
    );

    //  AIPlaysAll: the page "Collection" has them from now on.
    {
        auto all_boxes_data = living_dex_boxes_data;
        all_boxes_data.insert(all_boxes_data.end(), reject_boxes_data.begin(), reject_boxes_data.end());
        AIPlaysAll::Collection::boxes_seen(env.program_info().program_id, all_boxes_data, false);
    }

    if (DRY_RUN){
        save_boxes_data_to_json(living_dex_boxes_data, "living_boxes_unsorted.json");
        save_boxes_data_to_json(reject_boxes_data, "reject_boxes_unsorted.json");
    }

    //  Before the sorting: it can take hours, and the list is known now.
    LivingDexListFiles list_files(env.logger(), OUTPUT_FILE);
    std::vector<size_t> reject_boxes;
    for (size_t box = first_reject_box; box < REJECT_BOX_END; box++){
        reject_boxes.emplace_back(box);
    }
    LivingDexReport report = make_list(
        env, list_files, living_dex_order, living_dex_boxes_data, reject_boxes_data, reject_boxes, dex_filter(ot_name_normalized)
    );
    if (!report.enough_room){
        env.log_warning("There are not enough empty places to put Pokemon aside, so the sorting will stop before the end. Add reject boxes.");
    }

    std::ostringstream ss;

    for (size_t i = 0; i < living_dex_order.size(); i++){
        bool found = false;
        LivingDexEntry entry = living_dex_order[i];
        env.log_info("Looking for " + entry.slug + " in the living dex boxes.");
        for(size_t j = i; j < living_dex_boxes_data.size(); j++){
            if (!living_dex_boxes_data[j].has_value()){
                continue;
            }

            if (!is_viable_for_dex(entry, *living_dex_boxes_data[j], ot_name_normalized)){
                continue;
            }

            found = true;
            if (i == j){
                // already in the right spot, do nothing
                break;
            }
            else{

                BoxCursor pokemon_cursor = BoxCursor(LIVING_DEX_START_BOX - 1 + j / 30, (j / 6) % 5, j % 6);
                BoxCursor destination_cursor = BoxCursor(LIVING_DEX_START_BOX - 1 + i / 30, (i / 6) % 5, i % 6);

                if (!DRY_RUN){
                    ss << "Swapping " << living_dex_boxes_data[j] << " at " << pokemon_cursor << " and " << living_dex_boxes_data[i] << " at " << destination_cursor;
                    env.console.log_info(ss.str());
                    ss.str("");

                    move_box_pokemon(env, context, pokemon_cursor, destination_cursor);

                    stats.swaps++;
                    env.update_stats();
                }

                std::swap(living_dex_boxes_data[j], living_dex_boxes_data[i]);  
            }

            break;
        }

        if (found){
            continue;
        }

        env.log_info("Could not find a pokemon for " + entry.slug + " in the living dex boxes, looking in reject boxes for a valid match.");

        for (size_t j = 0; j < reject_boxes_data.size(); j++){
            if (!reject_boxes_data[j].has_value()){
                continue;
            }

            if (!is_viable_for_dex(entry, *reject_boxes_data[j], ot_name_normalized)){
                continue;
            }

            found = true;

            BoxCursor pokemon_cursor = BoxCursor(REJECT_BOX_START - 1 + j / 30, (j / 6) % 5, j % 6);
            BoxCursor destination_cursor = BoxCursor(LIVING_DEX_START_BOX - 1 + i / 30, (i / 6) % 5, i % 6);
            
            if (!DRY_RUN){
                ss << "Swapping " << reject_boxes_data[j] << " at " << pokemon_cursor << " and " << living_dex_boxes_data[i] << " at " << destination_cursor;
                env.console.log_info(ss.str());
                ss.str("");
                move_box_pokemon(env, context, pokemon_cursor, destination_cursor);
                stats.swaps++;
                env.update_stats();
            }

            std::swap(living_dex_boxes_data[i], reject_boxes_data[j]);

            break;
        }

        if (found){
            continue;
        }

        if (!living_dex_boxes_data[i].has_value()){
            continue;
        }

        // move the pokemon in the current living dex slot to the reject box or later in the living dex
        size_t empty_reject_slot = SIZE_MAX;
        size_t empty_living_dex_slot = SIZE_MAX;
        for (size_t j = 0; j < reject_boxes_data.size(); j++){
            if (!reject_boxes_data[j].has_value()){
                empty_reject_slot = j;
                break;
            }
        }
        if (empty_reject_slot == SIZE_MAX){
            env.log_warning("No empty reject box slots available to move pokemon out of the way, placing in open slot in living dex for now.");

            for (size_t j = i + 1; j < living_dex_boxes_data.size(); j++){
                if (!living_dex_boxes_data[j].has_value()){
                    empty_living_dex_slot = j;
                    break;
                }
            }
        }
        BoxCursor pokemon_cursor = BoxCursor(LIVING_DEX_START_BOX - 1 + i / 30, (i / 6) % 5, i % 6);
        BoxCursor destination_cursor;
        
        if (empty_reject_slot != SIZE_MAX){
            destination_cursor = BoxCursor(REJECT_BOX_START - 1 + empty_reject_slot / 30, (empty_reject_slot / 6) % 5, empty_reject_slot % 6);
        }
        else if (empty_living_dex_slot != SIZE_MAX){
            destination_cursor = BoxCursor(LIVING_DEX_START_BOX - 1 + empty_living_dex_slot / 30, (empty_living_dex_slot / 6) % 5, empty_living_dex_slot % 6);
        }
        else{
            throw UserSetupError(
                env.logger(),
                "ERROR: No empty slots available to move pokemon out of the way, please consider removing some duplicates or increasing the reject box range."
            );
        }

        if (!DRY_RUN){
            ss << "Moving " << living_dex_boxes_data[i] << " at " << pokemon_cursor << " to " << destination_cursor;
            env.console.log_info(ss.str());
            ss.str("");
            move_box_pokemon(env, context, pokemon_cursor, destination_cursor);
            stats.swaps++;
            env.update_stats();
        }

        if (empty_living_dex_slot != SIZE_MAX){
            std::swap(living_dex_boxes_data[i], living_dex_boxes_data[empty_living_dex_slot]);
        }
        else{
            std::swap(living_dex_boxes_data[i], reject_boxes_data[empty_reject_slot]);
        }
    }

    for (size_t i = living_dex_order.size(); i < living_dex_boxes_data.size(); i++){
        if (!living_dex_boxes_data[i].has_value()){
            continue;
        }

        size_t empty_reject_slot = SIZE_MAX;
        for (size_t j = 0; j < reject_boxes_data.size(); j++){
            if (!reject_boxes_data[j].has_value()){
                empty_reject_slot = j;
                break;
            }
        }

        if (empty_reject_slot == SIZE_MAX){
            break;
        }

        BoxCursor pokemon_cursor = BoxCursor(LIVING_DEX_START_BOX - 1 + i / 30, (i / 6) % 5, i % 6);
        BoxCursor destination_cursor = BoxCursor(REJECT_BOX_START - 1 + empty_reject_slot / 30, (empty_reject_slot / 6) % 5, empty_reject_slot % 6);

        if (!DRY_RUN){
            ss << "Moving " << living_dex_boxes_data[i] << " at " << pokemon_cursor << " to " << destination_cursor;
            env.console.log_info(ss.str());
            ss.str("");
            move_box_pokemon(env, context, pokemon_cursor, destination_cursor);
            stats.swaps++;
            env.update_stats();
        }
        
        std::swap(living_dex_boxes_data[i], reject_boxes_data[empty_reject_slot]);
        
    }

    if (DRY_RUN){
        save_boxes_data_to_json(living_dex_boxes_data, "living_boxes_sorted.json");
        save_boxes_data_to_json(reject_boxes_data, "reject_boxes_sorted.json");
    }else if (STATIC_GLOBALS.DEVELOPER_MODE && VERIFY_SORT){
        verify_box_sort(
            env, context, {{first_living_box, living_dex_boxes_data}, {first_reject_box, reject_boxes_data}},
            sort_preferences, OT_NAME_LANGUAGE, Language::None
        );
    }

    if (!DRY_RUN){
        //  Again, from the boxes as they are now: the same count, other places.
        LivingDexReport after = make_list(
            env, list_files, living_dex_order, living_dex_boxes_data, reject_boxes_data, reject_boxes, dex_filter(ot_name_normalized)
        );
        if (after.have != report.have || after.places_filled != report.places_filled){
            env.log_warning("The sorting did not give what the list expected: "
                + std::to_string(after.places_filled) + " places are filled, not " + std::to_string(report.places_filled)
                + ". Please report this. The list shows the boxes as they are now.");
        }
        report = std::move(after);
    }

    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, "Living dex: " + living_dex_summary(report) + ".");
}

}
}
}
