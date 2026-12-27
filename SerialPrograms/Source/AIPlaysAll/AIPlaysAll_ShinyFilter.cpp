/*  AIPlaysAll Shiny Filter
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <map>
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Pokemon/Resources/Pokemon_PokemonNames.h"
#include "Pokemon/Resources/Pokemon_PokemonSlugs.h"
#include "AIPlaysAll_ShinyFilter.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


std::string species_look_alike(const std::string& species){
    static const std::map<std::string, std::string> PAIRS{
        {"nidorina", "nidorino"}, {"nidorino", "nidorina"},
        {"nidoran-f", "nidoran-m"}, {"nidoran-m", "nidoran-f"},
    };
    const auto iter = PAIRS.find(species);
    return iter == PAIRS.end() ? std::string() : iter->second;
}

bool shiny_is_wanted(StopFor stop_for, const std::set<std::string>& list, const std::string& species){
    if (stop_for == StopFor::EVERY_SHINY || species.empty()){
        return true;
    }
    auto wanted = [&](const std::string& slug){
        return list.contains(slug) == (stop_for != StopFor::NOT_LISTED);
    };
    const std::string other = species_look_alike(species);
    return wanted(species) || (!other.empty() && wanted(other));
}

const std::shared_ptr<const StringSelectDatabase>& gen3_species(){
    static const std::shared_ptr<const StringSelectDatabase> species = []{
        const std::vector<std::string>& all = Pokemon::NATIONAL_DEX_SLUGS();
        std::vector<StringSelectEntry> entries;
        for (size_t c = 0; c < std::min<size_t>(all.size(), 386); c++){
            entries.emplace_back(all[c], Pokemon::get_pokemon_name(all[c]).display_name());
        }
        std::sort(entries.begin(), entries.end(), [](const StringSelectEntry& x, const StringSelectEntry& y){
            return x.display_name < y.display_name;
        });
        auto ret = std::make_shared<StringSelectDatabase>();
        for (StringSelectEntry& entry : entries){
            ret->add_entry(std::move(entry));
        }
        return ret;
    }();
    return species;
}



SpeciesRow::SpeciesRow(EditableTableOption& parent_table)
    : EditableTableRow(parent_table)
    , SPECIES(gen3_species(), LockMode::LOCK_WHILE_RUNNING, 0)
{
    PA_ADD_OPTION(SPECIES);
    SPECIES.add_listener(*this);
}
SpeciesRow::~SpeciesRow(){
    SPECIES.remove_listener(*this);
}
void SpeciesRow::on_config_value_changed(void* object){
    static_cast<SpeciesTable&>(parent()).row_changed();
}
std::unique_ptr<EditableTableRow> SpeciesRow::clone() const{
    auto ret = std::make_unique<SpeciesRow>(parent());
    ret->SPECIES.set_by_index(SPECIES.index());
    return ret;
}

SpeciesTable::SpeciesTable(std::string label, LockMode lock, bool saved)
    : EditableTableOption_t<SpeciesRow>(std::move(label), lock, saved, 50)
{}
std::vector<std::string> SpeciesTable::make_header() const{
    return {"Species"};
}
std::set<std::string> SpeciesTable::species() const{
    std::set<std::string> ret;
    for (const std::unique_ptr<SpeciesRow>& row : copy_snapshot()){
        ret.insert(row->SPECIES.slug());
    }
    return ret;
}
void SpeciesTable::set_species(const std::set<std::string>& species){
    clear();
    for (const std::string& slug : species){
        auto row = std::make_unique<SpeciesRow>(*this);
        if (row->SPECIES.set_by_slug(slug).empty()){
            append_row(std::move(row));
        }
    }
}

StopForOption::StopForOption()
    : EnumDropdownOption<StopFor>(
        "<b>Stop for:</b><br>A choice of species needs the game language above. The hunt runs from a shiny only when it "
        "read the same species three times; in doubt it stops.",
        {
            {StopFor::EVERY_SHINY,  "every",    "Every shiny"},
            {StopFor::LISTED,       "listed",   "Only the species in the list"},
            {StopFor::NOT_LISTED,   "others",   "Every species that is not in the list"},
            {StopFor::WISHES,       "wishes",   "Only my wish list (Goals and Catches)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        StopFor::EVERY_SHINY
    )
{}



namespace{

class Test_ShinyFilter : public UnitTest{
public:
    Test_ShinyFilter()
        : UnitTest("AIPlaysAll::ShinyFilter")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        struct Case{
            StopFor stop_for;
            std::set<std::string> list;
            const char* species;
            bool wanted;
        };
        const Case CASES[]{
            {StopFor::EVERY_SHINY,  {},                         "zubat",        true},
            {StopFor::EVERY_SHINY,  {"pikachu"},                "zubat",        true},
            {StopFor::LISTED,       {"pikachu", "abra"},        "pikachu",      true},
            {StopFor::LISTED,       {"pikachu", "abra"},        "zubat",        false},
            {StopFor::NOT_LISTED,   {"zubat", "geodude"},       "zubat",        false},
            {StopFor::NOT_LISTED,   {"zubat", "geodude"},       "clefairy",     true},
            {StopFor::WISHES,       {"abra"},                   "abra",         true},
            {StopFor::WISHES,       {"abra"},                   "zubat",        false},
            //  Not read: always stop.
            {StopFor::LISTED,       {"pikachu"},                "",             true},
            {StopFor::NOT_LISTED,   {"zubat"},                  "",             true},
            {StopFor::WISHES,       {},                         "",             true},
            //  The other of the pair may be the one on the screen.
            {StopFor::LISTED,       {"nidorino"},               "nidorina",     true},
            {StopFor::NOT_LISTED,   {"nidoran-f"},              "nidoran-f",    true},
            {StopFor::NOT_LISTED,   {"nidoran-f", "nidoran-m"}, "nidoran-f",    false},
        };
        for (const Case& item : CASES){
            if (shiny_is_wanted(item.stop_for, item.list, item.species) != item.wanted){
                return std::string("A shiny \"") + item.species + "\" is " + (item.wanted ? "not " : "") + "wanted in case " +
                    std::to_string(&item - CASES);
            }
        }

        const StringSelectDatabase& all = *gen3_species();
        if (all.size() != 386 || all[0].slug != "abra" || all.search_index_by_slug("deoxys") >= all.size()){
            return "The species of three generations are " + std::to_string(all.size());
        }
        SpeciesTable table("Test", LockMode::LOCK_WHILE_RUNNING);
        const std::set<std::string> some{"abra", "mr-mime", "nidoran-f", "deoxys"};
        table.set_species({"abra", "mr-mime", "nidoran-f", "deoxys", "no-such-species"});
        if (table.species() != some || table.current_rows() != 4){
            return "The table has other species than it was given.";
        }
        SpeciesTable copy("Test", LockMode::LOCK_WHILE_RUNNING);
        copy.load_json(table.to_json());
        if (copy.species() != some){
            return "The table comes back from the settings with other species.";
        }

        //  The table tells its listeners of another species in a row.
        struct Listener : public ConfigOption::Listener{
            int calls = 0;
            virtual void on_config_value_changed(void*) override{ calls++; }
        } listener;
        table.add_listener(listener);
        static_cast<SpeciesRow&>(*table.current_refs()[0]).SPECIES.set_by_slug("zubat");
        table.remove_listener(listener);
        if (listener.calls != 1 || !table.species().contains("zubat")){
            return "Another species in a row was told " + std::to_string(listener.calls) + " times.";
        }

        table.set_species({});
        if (!table.species().empty()){
            return "The table could not be emptied.";
        }
        return true;
    }
};

}

void add_tests_ShinyFilter(UnitTestDatabase& database){
    database.add<Test_ShinyFilter>();
}


}
}
