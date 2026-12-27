/*  Home Living Dex Report Tests
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  All boxes here are made up: no console and no picture is needed.
 *
 */

#include <algorithm>
#include <functional>
#include <map>
#include <random>
#include <set>
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "Pokemon/Resources/Pokemon_PokemonNames.h"
#include "PokemonHome_BoxSorterLivingDex.h"
#include "PokemonHome_LivingDexReport.h"
#include "PokemonHome_LivingDexReport_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonHome{
using namespace Pokemon;


namespace{

const char* const TEMPLATES[] = {
    "living_dex_by_forms.json", "living_dex_by_species.json",
    "ajp_final_form.json", "ajp_final_form_form.json", "ajp_living.json",
    "ajp_living_form.json", "ajp_living_form_lite.json",
    "pokepc_fully_sorted.json", "pokepc_fully_sorted_minimal.json",
    "pokepc_grouped_balanced.json", "pokepc_grouped_region.json",
    "pokepc_sorted_species.json", "pokepc_sorted_species_minimal.json", "pokepc_species_first.json"
};

struct CheckFailed{
    std::string message;
};
void check(bool ok, const std::string& what){
    if (!ok){
        throw CheckFailed{what};
    }
}
void check_equal(size_t is, size_t expected, const std::string& what){
    check(is == expected, what + ": expected " + std::to_string(expected) + ", is " + std::to_string(is));
}
void check_equal(const std::string& is, const std::string& expected, const std::string& what){
    check(is == expected, what + ": expected \"" + expected + "\", is \"" + is + "\"");
}

std::vector<LivingDexEntry> bundled(const std::string& file){
    const std::string path = RESOURCE_PATH() + "PokemonHome/DexTemplates/" + file;
    const JsonValue json = load_json_file(path);
    validate_living_dex_template(json, path);
    return read_living_dex_template(json, path);
}
size_t real_places(const std::vector<LivingDexEntry>& entries){
    return (size_t)std::count_if(entries.begin(), entries.end(), [](const LivingDexEntry& entry){ return entry.nat_id != 0; });
}

LivingDexEntry entry(
    const std::string& species, const std::string& form, uint16_t nat_id,
    PokemonType primary, PokemonType secondary, const std::string& slug, bool gender_difference = false
){
    LivingDexEntry ret;
    ret.species_slug = species;
    ret.form_slug = form;
    ret.nat_id = nat_id;
    ret.primary_type = primary;
    ret.secondary_type = secondary;
    ret.slug = slug;
    ret.has_gender_difference = gender_difference;
    return ret;
}
//  Bulbasaur, Ivysaur, Venusaur male, female, Gigantamax, Charmander, two Meowstic.
std::vector<LivingDexEntry> little_dex(){
    return {
        entry("bulbasaur", "none", 1, PokemonType::GRASS, PokemonType::POISON, "bulbasaur"),
        entry("ivysaur", "none", 2, PokemonType::GRASS, PokemonType::POISON, "ivysaur"),
        entry("venusaur", "none", 3, PokemonType::GRASS, PokemonType::POISON, "venusaur-male", true),
        entry("venusaur", "none", 3, PokemonType::GRASS, PokemonType::POISON, "venusaur-female", true),
        entry("venusaur", "gigantamax", 3, PokemonType::GRASS, PokemonType::POISON, "venusaur-gigantamax"),
        entry("charmander", "none", 4, PokemonType::FIRE, PokemonType::NONE, "charmander"),
        entry("meowstic", "male", 678, PokemonType::PSYCHIC, PokemonType::NONE, "meowstic-male"),
        entry("meowstic", "female", 678, PokemonType::PSYCHIC, PokemonType::NONE, "meowstic-female"),
    };
}

//  The Pokemon that an entry asks for.
CollectedPokemonInfo right_one(const LivingDexEntry& wanted, bool shiny = false){
    CollectedPokemonInfo ret{.preferences = nullptr};
    ret.national_dex_number = wanted.nat_id;
    ret.name_slug = wanted.species_slug;
    ret.primary_type = wanted.primary_type;
    ret.secondary_type = wanted.secondary_type;
    ret.shiny = shiny;
    ret.gmax = wanted.form_slug.starts_with("gigantamax");
    ret.gender = wanted.slug.ends_with("-female")
        ? StatsHuntGenderFilter::Female
        : wanted.slug.ends_with("-male") ? StatsHuntGenderFilter::Male : StatsHuntGenderFilter::Genderless;
    return ret;
}
LivingDexSlots full_boxes(const std::vector<LivingDexEntry>& entries){
    LivingDexSlots boxes;
    for (const LivingDexEntry& wanted : entries){
        boxes.emplace_back(wanted.nat_id == 0 ? std::optional<CollectedPokemonInfo>() : right_one(wanted));
    }
    boxes.resize((entries.size() + 29) / 30 * 30);
    return boxes;
}

LivingDexReport report_of(
    const std::vector<LivingDexEntry>& entries, LivingDexSlots living_dex, LivingDexSlots rejects = {},
    const LivingDexFilter& filter = {}, const LivingDexCounting& counting = {},
    const std::vector<LivingDexEntry>& known = {}
){
    living_dex.resize((std::max(entries.size(), living_dex.size()) + 29) / 30 * 30);
    rejects.resize((rejects.size() + 29) / 30 * 30);
    std::vector<size_t> reject_boxes;
    for (size_t box = 0; box < rejects.size() / 30; box++){
        reject_boxes.emplace_back(99 + box);
    }
    return make_living_dex_report({entries, known, living_dex, rejects, 6, reject_boxes, filter, counting});
}

const LivingDexLine* line_of(const LivingDexReport& report, const std::string& name){
    for (const LivingDexLine& line : report.lines){
        if (line.name == name){
            return &line;
        }
    }
    return nullptr;
}
const LivingDexLine& line_there(const LivingDexReport& report, const std::string& name){
    const LivingDexLine* line = line_of(report, name);
    if (line == nullptr){
        std::string names;
        for (const LivingDexLine& other : report.lines){
            names += names.empty() ? other.name : "; " + other.name;
        }
        throw CheckFailed{"No line \"" + name + "\" in: " + names.substr(0, 500)};
    }
    return *line;
}
std::string missing_names(const LivingDexReport& report){
    std::string ret;
    for (const LivingDexLine& line : report.lines){
        if (line.missing() != 0){
            ret += (ret.empty() ? "" : "; ") + line.name;
        }
    }
    return ret;
}
//  What holds for every report.
void check_sums(const LivingDexReport& report, const std::string& what){
    size_t wanted = 0;
    size_t have = 0;
    size_t waiting = 0;
    for (const LivingDexLine& line : report.lines){
        wanted += line.wanted;
        have += line.have;
        waiting += line.waiting.size();
        check(line.wanted >= line.have, what + ": more than wanted of " + line.name);
    }
    check_equal(report.wanted, wanted, what + ", wanted of the lines");
    check_equal(report.have, have, what + ", have of the lines");
    check_equal(report.missing(), waiting, what + ", a place for each missing one");
    wanted = 0;
    have = 0;
    for (const LivingDexRegion& region : report.regions){
        wanted += region.wanted;
        have += region.have;
    }
    check_equal(report.wanted, wanted, what + ", wanted of the regions");
    check_equal(report.have, have, what + ", have of the regions");
    const size_t used = (size_t)std::count(report.entry_have.begin(), report.entry_have.end(), true);
    check_equal(used + report.spare.size() + report.no_place.size(), report.pokemon, what + ", every Pokemon is somewhere");
}


//  The loop of BoxSorterLivingDex::program(), copied without the moves. False:
//  the program stops there, as there is no room.
bool sort_like_the_program(
    const std::vector<LivingDexEntry>& living_dex_order,
    LivingDexSlots& living_dex_boxes_data, LivingDexSlots& reject_boxes_data, const LivingDexFilter& filter
){
    for (size_t i = 0; i < living_dex_order.size(); i++){
        bool found = false;
        const LivingDexEntry& wanted = living_dex_order[i];
        for (size_t j = i; j < living_dex_boxes_data.size(); j++){
            if (living_dex_boxes_data[j].has_value() && fits_living_dex_entry(wanted, *living_dex_boxes_data[j], filter)){
                found = true;
                std::swap(living_dex_boxes_data[j], living_dex_boxes_data[i]);
                break;
            }
        }
        if (found){
            continue;
        }
        for (size_t j = 0; j < reject_boxes_data.size(); j++){
            if (reject_boxes_data[j].has_value() && fits_living_dex_entry(wanted, *reject_boxes_data[j], filter)){
                found = true;
                std::swap(living_dex_boxes_data[i], reject_boxes_data[j]);
                break;
            }
        }
        if (found || !living_dex_boxes_data[i].has_value()){
            continue;
        }

        size_t empty_reject_slot = SIZE_MAX;
        size_t empty_living_dex_slot = SIZE_MAX;
        for (size_t j = 0; j < reject_boxes_data.size(); j++){
            if (!reject_boxes_data[j].has_value()){
                empty_reject_slot = j;
                break;
            }
        }
        if (empty_reject_slot == SIZE_MAX){
            for (size_t j = i + 1; j < living_dex_boxes_data.size(); j++){
                if (!living_dex_boxes_data[j].has_value()){
                    empty_living_dex_slot = j;
                    break;
                }
            }
        }
        if (empty_reject_slot != SIZE_MAX){
            std::swap(living_dex_boxes_data[i], reject_boxes_data[empty_reject_slot]);
        }else if (empty_living_dex_slot != SIZE_MAX){
            std::swap(living_dex_boxes_data[i], living_dex_boxes_data[empty_living_dex_slot]);
        }else{
            return false;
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
        std::swap(living_dex_boxes_data[i], reject_boxes_data[empty_reject_slot]);
    }
    return true;
}

//  Boxes with a part of the living dex in any order, doubles, wrong ones and holes.
void fill_boxes(
    std::mt19937& random, const std::vector<LivingDexEntry>& entries, size_t percent,
    LivingDexSlots& living_dex, LivingDexSlots& rejects
){
    auto chance = [&](size_t in_hundred){ return random() % 100 < in_hundred; };
    LivingDexSlots all;
    for (const LivingDexEntry& wanted : entries){
        while (wanted.nat_id != 0 && chance(percent)){
            CollectedPokemonInfo pokemon = right_one(wanted, chance(5));
            if (chance(5)){
                pokemon.gmax = !pokemon.gmax;
            }
            if (chance(5)){
                pokemon.gender = StatsHuntGenderFilter::Female;
            }
            if (chance(3)){
                pokemon.primary_type = PokemonType::ROCK;
            }
            pokemon.ot_id = (uint32_t)all.size() + 1;       //  To tell them apart in this test.
            all.emplace_back(std::move(pokemon));
        }
    }
    living_dex.assign((entries.size() + 29) / 30 * 30, std::nullopt);
    rejects.assign((all.size() / 60 + 1) * 30, std::nullopt);
    std::vector<std::optional<CollectedPokemonInfo>*> every_slot;
    for (LivingDexSlots* boxes : {&living_dex, &rejects}){
        for (auto& slot : *boxes){
            every_slot.emplace_back(&slot);
        }
    }
    for (size_t i = every_slot.size(); i > 1; i--){
        std::swap(every_slot[i - 1], every_slot[random() % i]);
    }
    for (size_t i = 0; i < std::min(all.size(), every_slot.size()); i++){
        *every_slot[i] = all[i];
    }
}


//  ---------------------------------------------------------------------
//  The tests
//  ---------------------------------------------------------------------

void test_empty(Logger&){
    const LivingDexReport report = report_of(little_dex(), {});
    check_sums(report, "Empty");
    check_equal(report.have, 0, "Have");
    check_equal(report.wanted, 8, "Wanted");
    check_equal(living_dex_summary(report), "0 of 8 (0.0%), 8 missing", "Summary");
    check_equal(line_there(report, "Venusaur (Gigantamax)").waiting.at(0).to_str(), "box 7, row 1, column 5", "Its place");
}

void test_full(Logger&){
    const std::vector<LivingDexEntry> entries = little_dex();
    const LivingDexReport report = report_of(entries, full_boxes(entries));
    check_sums(report, "Full");
    check_equal(report.missing(), 0, "Missing");
    check_equal(report.places_filled, 8, "Places filled");
    check_equal(report.have_form_not_seen, 0, "The program sees all of these");
    check_equal(report.spare.size() + report.no_place.size() + report.misplaced.size(), 0, "Left over");
    check_equal(living_dex_summary(report), "8 of 8 (100%), complete", "Summary");
}

void test_missing_and_spare(Logger&){
    const std::vector<LivingDexEntry> entries = little_dex();
    LivingDexSlots boxes = full_boxes(entries);
    boxes[1].reset();               //  No Ivysaur,
    boxes[7] = right_one(entries[5]);       //  and a second Charmander in the place of a Meowstic.
    const LivingDexReport report = report_of(entries, boxes, {right_one(entries[0]), right_one(entries[2])});
    check_sums(report, "Middle");
    check_equal(missing_names(report), "Ivysaur; Meowstic (female)", "Missing");
    check_equal(line_there(report, "Ivysaur").waiting.at(0).to_str(), "box 7, row 1, column 2", "Its place");
    check_equal(line_there(report, "Ivysaur").dex_number, 2, "Its number");
    check_equal(report.spare.size(), 3, "Spare");
    check_equal(report.spare[0].why + ", " + report.spare[0].now.to_str(), "another Charmander, box 7, row 2, column 2", "Spare 1");
    check_equal(report.spare[1].why + ", " + report.spare[1].now.to_str(), "another Bulbasaur, box 100, row 1, column 1", "Spare 2");
    check_equal(report.spare[2].why, "another Venusaur (male)", "Spare 3");
}

void test_shiny(Logger&){
    const std::vector<LivingDexEntry> entries = little_dex();
    LivingDexSlots boxes = full_boxes(entries);
    boxes[0] = right_one(entries[0], true);
    LivingDexReport report = report_of(entries, boxes);
    check_equal(missing_names(report), "Bulbasaur", "A shiny one is not for a usual living dex, as in the sorter");
    check_equal(report.no_place.at(0).name + ": " + report.no_place[0].why, "Bulbasaur (shiny): shiny, and Shiny Dex is off", "Why");

    LivingDexFilter filter;
    filter.shiny = true;
    report = report_of(entries, boxes, {}, filter);
    check_sums(report, "Shiny");
    check_equal(report.have, 1, "Shiny dex");
    check_equal(report.no_place.size(), 7, "The others");
    check_equal(report.no_place[0].why, "not shiny, and Shiny Dex is on", "Why not");
}

void test_ot_name(Logger&){
    const std::vector<LivingDexEntry> entries = little_dex();
    LivingDexSlots boxes = full_boxes(entries);
    boxes[0]->ot_name = "major";
    boxes[1]->ot_name = "<b>other";
    LivingDexFilter filter;
    filter.check_ot_name = true;
    filter.ot_name = "major";
    const LivingDexReport report = report_of(entries, boxes, {}, filter);
    check_sums(report, "OT name");
    check_equal(report.have, 1, "Have");
    check_equal(report.no_place.at(0).why, "another OT name (<b>other)", "Why");
    check_equal(report.no_place.at(1).why, "no OT name was read", "Why, nothing read");
    LivingDexListInfo info;
    info.filter = filter;
    const std::string html = living_dex_report_to_html(report, info);
    check(html.find("&lt;b&gt;other") != std::string::npos && html.find("<b>other") == std::string::npos, "Names are escaped in the page");
}

void test_genders(Logger&){
    const std::vector<LivingDexEntry> entries = little_dex();

    //  Two males: one is spare, the female is missing.
    LivingDexReport report = report_of(entries, {right_one(entries[2]), right_one(entries[2])});
    check_equal(line_there(report, "Venusaur (male)").have, 1, "Male");
    check_equal(line_there(report, "Venusaur (female)").have, 0, "Female");
    check_equal(report.spare.size(), 1, "Spare");

    //  The sorter does not look at the gender of a Meowstic: it puts this female
    //  in the place of the male. The list knows better.
    report = report_of(entries, {right_one(entries[7])});
    check_sums(report, "Meowstic");
    check_equal(line_there(report, "Meowstic (female)").have, 1, "Female Meowstic");
    check_equal(line_there(report, "Meowstic (male)").have, 0, "Male Meowstic");
    check_equal(line_there(report, "Meowstic (male)").notes.at(0),
        "Sorting puts one in this place that is not right: Meowstic (female).", "It says so");
    check_equal(report.misplaced.size(), 1, "Not in its place");
    check_equal(report.misplaced[0].sorted_to, "the place of Meowstic (male) (box 7, row 2, column 1)", "Where it goes");

    //  Both there, the wrong way around: nothing is missing.
    report = report_of(entries, {right_one(entries[7]), right_one(entries[6])});
    check_equal(line_there(report, "Meowstic (male)").have + line_there(report, "Meowstic (female)").have, 2, "Both");
    check_equal(report.misplaced.size(), 2, "Both to be swapped");
}

void test_gigantamax(Logger&){
    const std::vector<LivingDexEntry> entries = little_dex();
    CollectedPokemonInfo gigantamax_male = right_one(entries[2]);
    gigantamax_male.gmax = true;

    //  The only male is a Gigantamax one: it is one Pokemon, not two.
    LivingDexReport report = report_of(entries, {gigantamax_male});
    check_equal(line_there(report, "Venusaur (male)").have, 1, "It is a male");
    check_equal(line_there(report, "Venusaur (Gigantamax)").have, 0, "It is not there twice");
    check_equal(line_there(report, "Venusaur (Gigantamax)").notes.at(0), "You have one, but it already counts for Venusaur (male).", "Note");

    //  The sorter takes the first that fits for the male, and has no Gigantamax
    //  one left. The player has both.
    report = report_of(entries, {gigantamax_male, right_one(entries[2])});
    check_equal(line_there(report, "Venusaur (male)").have, 1, "Male");
    check_equal(line_there(report, "Venusaur (Gigantamax)").have, 1, "Gigantamax");
    check_equal(report.places_filled, 1, "The sorter fills one place");
    check_equal(report.misplaced.size(), 2, "Both are said");
    check_equal(report.misplaced[0].sorted_to, "the reject boxes", "The male is left over");
    check_sums(report, "Gigantamax");
}

void test_forms_that_look_alike(Logger&){
    const std::vector<LivingDexEntry> entries = bundled("living_dex_by_forms.json");
    const std::vector<LivingDexEntry> one_each = bundled("ajp_living.json");
    CollectedPokemonInfo unown;
    size_t first = 0;
    for (size_t i = 0; i < entries.size(); i++){
        if (entries[i].slug == "unown-a"){
            unown = right_one(entries[i]);
            first = i;
        }
    }
    LivingDexReport report = report_of(entries, {unown, unown, unown}, {}, {}, {}, entries);
    check_sums(report, "Unown");
    const LivingDexLine line = line_there(report, "Unown");
    check_equal(line.wanted, 28, "All letters in one line");
    check_equal(line.have, 3, "Three of them");
    check_equal(line.forms.size(), 28, "The letters");
    check(!line.form_is_seen, "It does not say which ones");
    check_equal(report.have_form_not_seen, 3, "Counted, not checked");
    check_equal(line.waiting.at(0).box, 7 + (first + 3) / 30, "The first place that waits");
    check(line_of(report, "Unown (A)") == nullptr, "No letter is called there or missing");

    //  28 times the same letter fills all places. It is still not checked.
    report = report_of(entries, LivingDexSlots(28, unown), {}, {}, {}, entries);
    check_equal(line_there(report, "Unown").missing(), 0, "Counted");
    check_equal(report.have_form_not_seen, 28, "Still not checked");
    LivingDexListInfo info;
    check(living_dex_report_to_html(report, info).find("28 of these are counted, but not checked") != std::string::npos, "The page says so");

    //  A male Pikachu can be one with a cap.
    check(!line_there(report, "Pikachu (male)").form_is_seen, "Pikachu");
    check(line_there(report, "Pikachu (male)").notes.at(0).find("Pikachu (Kanto Cap)") != std::string::npos, "Pikachu with a cap");
    //  What types, gender or Gigantamax tell apart, is seen.
    for (const char* name : {
        "Raichu (Alolan)", "Sneasel (Hisuian, female)", "Rotom (Heat)", "Tauros (Paldean Aqua Breed)",
        "Venusaur (Gigantamax)", "Urshifu (Gigantamax Rapid Strike Style)", "Basculegion (female)", "Wormadam (Sandy Cloak)"
    }){
        check(line_there(report, name).form_is_seen, std::string("The program sees a ") + name);
    }
    for (const LivingDexLine& each : report.lines){
        for (const char* seen : {"Alolan", "Galarian", "Hisuian", "Paldean", "Gigantamax"}){
            check(each.form_is_seen || each.name.find(seen) == std::string::npos, "Types tell a regional form apart: " + each.name);
        }
    }

    //  A style with one Unown: the program does not see that it is an A.
    report = report_of(one_each, {unown, unown}, {}, {}, {}, entries);
    check(!line_there(report, "Unown").form_is_seen, "One Unown");
    check_equal(line_there(report, "Unown").notes.at(0),
        "This style asks for the form A. The program cannot see which form it is: 27 other forms look the same to it.", "Note");
    check_equal(report.spare.at(0).why, "another Unown", "No letter for a spare one");
    check(line_there(report, "Wormadam (Plant Cloak)").form_is_seen, "The types of a Wormadam say which one it is");
}

void test_counting(Logger&){
    const std::vector<LivingDexEntry> entries = little_dex();
    LivingDexCounting counting;
    counting.genders = false;
    LivingDexReport report = report_of(entries, {right_one(entries[3])}, {}, {}, counting);
    check_sums(report, "One gender is enough");
    check_equal(report.wanted, 6, "Without the second Venusaur and Meowstic");
    check_equal(line_there(report, "Venusaur (male or female)").have, 1, "The female is enough");
    check_equal(line_there(report, "Meowstic (male or female)").have, 0, "No Meowstic");

    counting = {};
    counting.gigantamax = false;
    report = report_of(entries, {}, {}, {}, counting);
    check_equal(report.wanted, 7, "Without Gigantamax");
    check_equal(report.entries_not_counted, 1, "One place left out");

    //  With everything off, one of each species is left.
    const std::vector<LivingDexEntry> forms = bundled("living_dex_by_forms.json");
    counting = {};
    counting.genders = false;
    counting.regional_forms = false;
    counting.gigantamax = false;
    counting.other_forms = false;
    for (const char* file : TEMPLATES){
        const std::vector<LivingDexEntry> each = bundled(file);
        std::set<uint16_t> species;
        for (const LivingDexEntry& wanted : each){
            species.insert(wanted.nat_id);
        }
        species.erase(0);
        report = report_of(each, {}, {}, {}, counting, forms);
        check_sums(report, file);
        check_equal(report.wanted, species.size(), std::string(file) + ": one of each species is left");
        report = report_of(each, full_boxes(each), {}, {}, counting, forms);
        check_equal(report.missing(), 0, std::string(file) + ": all there");
        check_equal(report.have_form_not_seen, 0, std::string(file) + ": any form will do, so there is nothing to check");
    }

    report = report_of(forms, {right_one(entry("rotom", "heat", 479, PokemonType::ELECTRIC, PokemonType::FIRE, "rotom-heat"))}, {}, {}, counting, forms);
    check_equal(line_there(report, "Rotom (any form)").have, 1, "A Heat Rotom is a Rotom when one form is enough");
    check_equal(line_there(report, "Unown (any form)").wanted, 1, "One Unown");

    //  A template with only a regional form of a species still counts it.
    counting = {};
    counting.regional_forms = false;
    report = report_of({entry("raichu", "alolan", 26, PokemonType::ELECTRIC, PokemonType::PSYCHIC, "raichu-alolan")}, {}, {}, {}, counting);
    check_equal(report.wanted, 1, "A species never drops out");
}

void test_templates(Logger&){
    const std::vector<LivingDexEntry> known = bundled("living_dex_by_forms.json");
    std::mt19937 random(20261227);
    for (const char* file : TEMPLATES){
        const std::vector<LivingDexEntry> entries = bundled(file);
        const size_t places = real_places(entries);

        LivingDexReport report = report_of(entries, {}, {}, {}, {}, known);
        check_sums(report, std::string(file) + ", empty");
        check_equal(report.wanted, places, std::string(file) + ": every place counts");
        check_equal(report.have, 0, std::string(file) + ": nothing there");
        for (const LivingDexEntry& each : entries){
            check(each.nat_id == 0 || get_pokemon_name_nothrow(each.species_slug) != nullptr, std::string(file) + ": no name for " + each.species_slug);
        }
        for (const LivingDexLine& line : report.lines){
            const size_t details = line.name.find('(');
            check(details == std::string::npos || line.name.find('-', details) == std::string::npos, "A readable form: " + line.name);
        }

        report = report_of(entries, full_boxes(entries), {}, {}, {}, known);
        check_sums(report, std::string(file) + ", full");
        check_equal(report.missing(), 0, std::string(file) + ": all there");
        check_equal(report.places_filled, places, std::string(file) + ": every place filled");
        check_equal(report.spare.size() + report.no_place.size() + report.misplaced.size(), 0, std::string(file) + ": nothing left over");

        LivingDexSlots living_dex, rejects;
        fill_boxes(random, entries, 40, living_dex, rejects);
        for (size_t choice = 0; choice < 16; choice++){
            LivingDexCounting counting;
            counting.genders = (choice & 1) == 0;
            counting.regional_forms = (choice & 2) == 0;
            counting.gigantamax = (choice & 4) == 0;
            counting.other_forms = (choice & 8) == 0;
            check_sums(report_of(entries, living_dex, rejects, {}, counting, known), std::string(file) + ", choice " + std::to_string(choice));
        }
    }
}

//  The list says what the sorter leaves behind, place by place.
void test_same_as_the_sorter(Logger&){
    std::mt19937 random(27122026);
    size_t stopped = 0;
    for (size_t round = 0; round < 60; round++){
        const std::vector<LivingDexEntry> entries = round % 2 == 0
            ? little_dex()
            : bundled(TEMPLATES[(round / 2) % std::size(TEMPLATES)]);
        LivingDexSlots living_dex, rejects;
        fill_boxes(random, entries, 20 + round, living_dex, rejects);
        LivingDexFilter filter;
        filter.shiny = round % 7 == 0;

        const LivingDexPlan plan = plan_living_dex(entries, living_dex, rejects, filter);
        const LivingDexReport before = report_of(entries, living_dex, rejects, filter);
        check_sums(before, "Round " + std::to_string(round));

        LivingDexSlots sorted = living_dex;
        LivingDexSlots left = rejects;
        const bool finished = sort_like_the_program(entries, sorted, left, filter);
        check(finished == plan.enough_room, "The plan knows when there is no room");
        if (!finished){
            stopped++;
            continue;
        }
        auto id_of = [&](size_t slot) -> uint32_t{
            if (slot == LivingDexPlan::NO_POKEMON){
                return 0;
            }
            return slot < living_dex.size() ? living_dex[slot]->ot_id : rejects[slot - living_dex.size()]->ot_id;
        };
        size_t filled = 0;
        for (size_t i = 0; i < sorted.size(); i++){
            check(id_of(plan.living_dex[i]) == (sorted[i] ? sorted[i]->ot_id : 0), "Living dex slot " + std::to_string(i));
            if (i < entries.size() && sorted[i]){
                check(fits_living_dex_entry(entries[i], *sorted[i], filter), "Only what fits stays in a place");
                filled++;
            }
        }
        for (size_t i = 0; i < left.size(); i++){
            check(id_of(plan.rejects[i]) == (left[i] ? left[i]->ot_id : 0), "Reject slot " + std::to_string(i));
        }
        check_equal(before.places_filled, filled, "Places filled");

        //  The list of the sorted boxes is the same list.
        const LivingDexReport after = report_of(entries, sorted, left, filter);
        check_equal(after.have, before.have, "Have, after the sorting");
        check_equal(after.places_filled, before.places_filled, "Places filled, after the sorting");
        check_equal(missing_names(after), missing_names(before), "Missing, after the sorting");
    }
    check(stopped > 0 && stopped < 50, "Both kinds were tried: " + std::to_string(stopped) + " without room");
}

void test_since_last_time(Logger& logger){
    const std::vector<LivingDexEntry> entries = bundled("living_dex_by_forms.json");
    std::map<std::string, CollectedPokemonInfo> by_slug;
    for (const LivingDexEntry& wanted : entries){
        by_slug.emplace(wanted.slug, right_one(wanted));
    }
    const std::string name = "living-dex-report-test";
    const Filesystem::Path html_path(USER_FILE_PATH() + name + "-list.html");
    const Filesystem::Path json_path(USER_FILE_PATH() + name + "-list.json");
    Filesystem::remove_no_throw(html_path);
    Filesystem::remove_no_throw(json_path);

    LivingDexListInfo info;
    info.style = "Sorted by Forms";
    info.made = "2026-12-20 14:00";
    {
        LivingDexListFiles files(logger, name);
        LivingDexReport report = report_of(entries, {by_slug["bulbasaur"], by_slug["venusaur-male"], by_slug["unown-a"]}, {}, {}, {}, entries);
        files.write(report, info, entries);
        check_equal(living_dex_summary(report), "3 of 1,427 (0.2%), 1,424 missing", "First time");
    }
    check(Filesystem::exists(html_path) && Filesystem::exists(json_path), "Both files are there");

    info.made = "2026-12-27 15:30";
    const LivingDexSlots now{by_slug["bulbasaur"], by_slug["venusaur-female"], by_slug["unown-b"], by_slug["unown-c"], by_slug["charmander"]};
    {
        LivingDexListFiles files(logger, name);
        //  Before and after the sorting: the last time stays the last time.
        for (size_t c = 0; c < 2; c++){
            LivingDexReport report = report_of(entries, now, {}, {}, {}, entries);
            files.write(report, info, entries);
            check_equal(living_dex_summary(report), "5 of 1,427 (0.3%), 1,422 missing, 3 new since last time, 1 no longer there", "Second time");
            check_equal(report.compared_with, "2026-12-20 14:00", "When that was");
            std::string fresh;
            for (const std::string& each : report.fresh){
                fresh += each + "; ";
            }
            check_equal(fresh, "Venusaur (female); Charmander; Unown, 1 form; ", "New, and no letter is named");
            check_equal(report.gone.at(0), "Venusaur (male)", "Gone");
        }
    }
    const JsonValue json = load_json_file(json_path.string());
    const JsonObject& saved = json.to_object_throw();
    check_equal((size_t)saved.get_integer_throw("have"), 5, "Saved");
    check_equal((size_t)saved.get_object_throw("previous").get_integer_throw("have"), 3, "The last time is kept");
    check(saved.get_object_throw("previous").get_value("previous") == nullptr, "Only one time back");

    //  Another choice of what counts is no catch.
    LivingDexListInfo other = info;
    other.counting.genders = false;
    LivingDexReport report = report_of(entries, now, {}, {}, other.counting, entries);
    compare_with_previous(report, other, entries, saved.get_object_throw("previous"));
    check_equal(report.fresh_count, 2, "One gender is enough: Charmander and an Unown");
    check_equal(report.gone_count, 0, "And no Venusaur is gone");

    other = info;
    other.filter.shiny = true;
    report = report_of(entries, now, {}, other.filter);
    compare_with_previous(report, other, entries, saved);
    check(report.compared_with.empty() && !report.not_compared_because.empty(), "A shiny dex is not compared with a usual one");
    const std::vector<LivingDexEntry> another = bundled("ajp_living.json");
    report = report_of(another, now);
    compare_with_previous(report, info, another, saved);
    check(report.compared_with.empty() && !report.not_compared_because.empty(), "Another style is not compared");

    //  A broken file is no reason to stop.
    {
        JsonArray broken;
        broken.push_back(1);
        broken.dump(json_path.string());
        LivingDexListFiles files(logger, name);
        report = report_of(entries, now);
        files.write(report, info, entries);
        check(report.compared_with.empty(), "Nothing to compare with");
        check_equal((size_t)load_json_file(json_path.string()).to_object_throw().get_integer_throw("have"), 5, "Written again");
    }
    Filesystem::remove_no_throw(html_path);
    Filesystem::remove_no_throw(json_path);
}

void test_places(Logger&){
    check_equal(places_to_str({}), "", "None");
    check_equal(places_to_str({{7, 3, 2}}), "box 7, row 3, column 2", "One");
    check_equal(places_to_str({{7, 3, 5}, {7, 3, 6}, {7, 4, 1}, {8, 1, 1}, {8, 1, 2}, {8, 1, 4}}),
        "box 7: row 3 columns 5-6, row 4 column 1; box 8: row 1 columns 1-2, row 1 column 4", "More");

    //  Living dex in the boxes 11 to 20 (from 0: 10 to 19).
    auto text = [](const std::vector<size_t>& boxes){
        std::string ret;
        for (size_t box : boxes){
            ret += std::to_string(box) + " ";
        }
        return ret;
    };
    check_equal(text(reject_boxes_to_look_at(10, 10, 0, 1, 200)), "0 ", "One other box");
    check_equal(text(reject_boxes_to_look_at(10, 10, 12, 3, 200)), "", "Part of the living dex already");
    check_equal(text(reject_boxes_to_look_at(10, 10, 8, 14, 200)), "8 9 20 21 ", "Around it");
    check_equal(text(reject_boxes_to_look_at(10, 10, 20, 5, 22)), "20 21 ", "As far as HOME has boxes");
}

void test_options(Logger&){
    BoxSorterLivingDex sorter;
    JsonObject settings;
    settings["DRY_RUN"] = true;
    sorter.load_json(settings.clone());
    JsonObject saved = std::move(sorter.to_json().to_object_throw());
    check(saved.get_boolean_throw("DRY_RUN"), "The saved name of Dry Run is still the same");
    check(!saved.get_boolean_throw("LIST_ONLY"), "Off by default");
    for (const char* name : {"GENDERS", "REGIONAL_FORMS", "GIGANTAMAX", "OTHER_FORMS"}){
        check(saved.get_object_throw("COUNTING").get_boolean_throw(name), std::string("Counts by default: ") + name);
    }
    auto disabled = [&]{
        size_t count = 0;
        for (ConfigOption* option : dynamic_cast<BatchOption&>(sorter.options()).options()){
            count += option->visibility() == ConfigOptionState::DISABLED ? 1 : 0;
        }
        return count;
    };
    check_equal(disabled(), 0, "Everything can be chosen");
    settings["LIST_ONLY"] = true;
    sorter.load_json(settings.clone());
    check_equal(disabled(), 1, "Dry Run says nothing when nothing is sorted");
    sorter.restore_defaults();
    check_equal(disabled(), 0, "And comes back");
}


class Test_LivingDexReport : public UnitTest{
public:
    Test_LivingDexReport(const std::string& name, std::function<void(Logger&)> test)
        : UnitTest("PokemonHome::LivingDexReport - " + name)
        , m_test(std::move(test))
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        try{
            m_test(logger);
        }catch (const CheckFailed& e){
            return UnitTestResult(e.message);
        }
        return true;
    }

private:
    std::function<void(Logger&)> m_test;
};

}


void add_tests_LivingDexReport(UnitTestDatabase& database){
    database.add<Test_LivingDexReport>("Empty", test_empty);
    database.add<Test_LivingDexReport>("Full", test_full);
    database.add<Test_LivingDexReport>("Missing and spare", test_missing_and_spare);
    database.add<Test_LivingDexReport>("Shiny dex", test_shiny);
    database.add<Test_LivingDexReport>("OT name", test_ot_name);
    database.add<Test_LivingDexReport>("Genders", test_genders);
    database.add<Test_LivingDexReport>("Gigantamax", test_gigantamax);
    database.add<Test_LivingDexReport>("Forms that look alike", test_forms_that_look_alike);
    database.add<Test_LivingDexReport>("What counts", test_counting);
    database.add<Test_LivingDexReport>("Bundled templates", test_templates);
    database.add<Test_LivingDexReport>("The same as the sorter", test_same_as_the_sorter);
    database.add<Test_LivingDexReport>("Since last time", test_since_last_time);
    database.add<Test_LivingDexReport>("Places and boxes", test_places);
    database.add<Test_LivingDexReport>("Options", test_options);
}


}
}
}
