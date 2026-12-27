/*  Home Living Dex Report
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <compare>
#include <map>
#include <set>
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Pokemon/Pokemon_BoxCursor.h"
#include "Pokemon/Resources/Pokemon_PokemonNames.h"
#include "PokemonHome_LivingDexReport.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonHome{
using namespace Pokemon;


namespace{

constexpr size_t NO_POKEMON = LivingDexPlan::NO_POKEMON;
constexpr size_t NO_ENTRY = (size_t)0 - 1;

LivingDexPlace place_in_box(size_t box, size_t slot){
    const BoxCursor cursor(slot);
    return {box + 1, cursor.row + 1, cursor.column + 1};
}


//  ---------------------------------------------------------------------
//  What the program can see of an entry
//  ---------------------------------------------------------------------

enum class FormKind{
    BASE,           //  "none", and the pairs that are only a male and a female.
    REGIONAL,
    GIGANTAMAX,
    OTHER,          //  Letters, patterns, caps, ...
};
FormKind form_kind(const LivingDexEntry& entry){
    const std::string& form = entry.form_slug;
    if (form == "none" || form == "male" || form == "female"){
        return FormKind::BASE;
    }
    if (form.starts_with("gigantamax")){
        return FormKind::GIGANTAMAX;
    }
    for (const char* region : {"alolan", "galarian", "hisuian", "paldean"}){
        if (form.starts_with(region)){
            return FormKind::REGIONAL;
        }
    }
    return FormKind::OTHER;
}

//  Meowstic and three others have no "gender difference" in the templates but
//  the forms "male" and "female". The sorter does not look at their gender; the
//  list does, as it was read. A style with one Meowstic calls it "male" as well,
//  but then its name (the slug) does not say so and any Meowstic will do.
StatsHuntGenderFilter wanted_gender(const LivingDexEntry& entry){
    if (entry.has_gender_difference || entry.form_slug == "male" || entry.form_slug == "female"){
        if (entry.slug.ends_with("-male")){
            return StatsHuntGenderFilter::Male;
        }
        if (entry.slug.ends_with("-female")){
            return StatsHuntGenderFilter::Female;
        }
    }
    return StatsHuntGenderFilter::Any;
}

struct Look{
    uint16_t nat_id;
    PokemonType primary_type;
    PokemonType secondary_type;
    bool gigantamax;
    StatsHuntGenderFilter gender;

    auto operator<=>(const Look&) const = default;
};
Look look_of(const LivingDexEntry& entry){
    return {
        entry.nat_id, entry.primary_type, entry.secondary_type,
        form_kind(entry) == FormKind::GIGANTAMAX, wanted_gender(entry)
    };
}
//  Whether one Pokemon can look like both.
bool looks_can_match(const Look& x, const Look& y){
    return x.nat_id == y.nat_id
        && x.primary_type == y.primary_type && x.secondary_type == y.secondary_type
        && x.gigantamax == y.gigantamax
        && (x.gender == y.gender || x.gender == StatsHuntGenderFilter::Any || y.gender == StatsHuntGenderFilter::Any);
}

//  The sorter's rule, and nothing that was read speaks against it.
bool fits_as_far_as_seen(const LivingDexEntry& entry, const CollectedPokemonInfo& pokemon, const LivingDexFilter& filter){
    if (!fits_living_dex_entry(entry, pokemon, filter)){
        return false;
    }
    const StatsHuntGenderFilter gender = wanted_gender(entry);
    if (gender != StatsHuntGenderFilter::Any && gender != pokemon.gender){
        return false;
    }
    //  The sorter only asks this of the form "gigantamax", not of "gigantamax-rapid-strike-style".
    return form_kind(entry) != FormKind::GIGANTAMAX || pokemon.gmax;
}


//  ---------------------------------------------------------------------
//  Names
//  ---------------------------------------------------------------------

std::string capitalized(const std::string& slug){
    static const std::map<std::string, std::string> SPECIAL{
        {"none", "usual form"}, {"exclamation", "!"}, {"question", "?"},
        {"ten-percent", "10%"}, {"fifty-percent", "50%"}, {"poke-ball", "Pok\u00e9 Ball"},
    };
    const auto iter = SPECIAL.find(slug);
    if (iter != SPECIAL.end()){
        return iter->second;
    }
    std::string ret;
    std::string word;
    auto add_word = [&]{
        if (word.empty()){
            return;
        }
        const bool minor = !ret.empty() && (word == "of" || word == "the" || word == "and");
        if (!minor && 'a' <= word[0] && word[0] <= 'z'){
            word[0] = (char)(word[0] - 'a' + 'A');
        }
        ret += ret.empty() ? word : " " + word;
        word.clear();
    };
    for (char ch : slug){
        if (ch == '-' || ch == '_' || ch == ' '){
            add_word();
        }else{
            word += ch;
        }
    }
    add_word();
    return ret;
}

std::string species_name(const std::string& slug){
    const PokemonNames* name = get_pokemon_name_nothrow(slug);
    return name == nullptr ? capitalized(slug) : name->display_name();
}

std::string joined(const std::vector<std::string>& parts, const char* separator = ", "){
    std::string ret;
    for (const std::string& part : parts){
        ret += ret.empty() ? part : separator + part;
    }
    return ret;
}
std::string with_details(const std::string& name, const std::vector<std::string>& details){
    return details.empty() ? name : name + " (" + joined(details) + ")";
}

std::string gender_name(StatsHuntGenderFilter gender){
    switch (gender){
    case StatsHuntGenderFilter::Male:   return "male";
    case StatsHuntGenderFilter::Female: return "female";
    default:                            return "";
    }
}

std::string entry_name(const LivingDexEntry& entry){
    std::vector<std::string> details;
    if (form_kind(entry) != FormKind::BASE){
        details.emplace_back(capitalized(entry.form_slug));
    }
    const std::string gender = gender_name(wanted_gender(entry));
    if (!gender.empty()){
        details.emplace_back(gender);
    }
    return with_details(species_name(entry.species_slug), details);
}
std::string pokemon_name(const CollectedPokemonInfo& pokemon){
    std::vector<std::string> details;
    const std::string gender = gender_name(pokemon.gender);
    if (!gender.empty()){
        details.emplace_back(gender);
    }
    if (pokemon.gmax){
        details.emplace_back("Gigantamax");
    }
    if (pokemon.shiny){
        details.emplace_back("shiny");
    }
    return with_details(species_name(pokemon.name_slug), details);
}

}


//  ---------------------------------------------------------------------
//  The template, and the rule of the sorter
//  ---------------------------------------------------------------------

std::vector<LivingDexEntry> read_living_dex_template(const JsonValue& json, const std::string& path){
    const JsonArray& slugs = json.to_array_throw(path);
    std::vector<LivingDexEntry> entries;
    entries.reserve(slugs.size());
    for (const JsonValue& entry_value : slugs){
        const JsonObject& obj = entry_value.to_object_throw(path);
        LivingDexEntry entry;
        entry.species_slug = obj.get_string_throw("species_slug", path);
        entry.form_slug = obj.get_string_throw("form_slug", path);
        entry.nat_id = (uint16_t)obj.get_integer_throw("natID", path);
        entry.primary_type = POKEMON_TYPE_SLUGS().get_enum(obj.get_string_throw("primaryType", path), PokemonType::NONE);
        entry.secondary_type = POKEMON_TYPE_SLUGS().get_enum(obj.get_string_default("secondaryType", "none"), PokemonType::NONE);
        entry.slug = obj.get_string_throw("slug", path);
        entry.has_gender_difference = obj.get_boolean_throw("has_gender_difference", path);
        entries.emplace_back(std::move(entry));
    }
    return entries;
}

bool fits_living_dex_entry(
    const LivingDexEntry& entry,
    const CollectedPokemonInfo& pokemon,
    const LivingDexFilter& filter
){
    if (filter.check_ot_name && filter.ot_name != pokemon.ot_name){
        return false;
    }
    if (filter.shiny != pokemon.shiny){
        return false;
    }
    if (entry.nat_id != pokemon.national_dex_number){
        return false;
    }
    if (entry.has_gender_difference){
        if (entry.slug.ends_with("-female") && pokemon.gender != StatsHuntGenderFilter::Female){
            return false;
        }
        if (entry.slug.ends_with("-male") && pokemon.gender != StatsHuntGenderFilter::Male){
            return false;
        }
    }
    if (entry.primary_type != pokemon.primary_type || entry.secondary_type != pokemon.secondary_type){
        return false;
    }
    if (entry.form_slug == "gigantamax" && !pokemon.gmax){
        return false;
    }
    return true;
}


//  ---------------------------------------------------------------------
//  What the sorter makes of the boxes
//  ---------------------------------------------------------------------

LivingDexPlan plan_living_dex(
    const std::vector<LivingDexEntry>& entries,
    const LivingDexSlots& living_dex, const LivingDexSlots& rejects,
    const LivingDexFilter& filter
){
    LivingDexPlan plan;
    for (size_t i = 0; i < living_dex.size(); i++){
        plan.living_dex.emplace_back(living_dex[i].has_value() ? i : NO_POKEMON);
    }
    for (size_t i = 0; i < rejects.size(); i++){
        plan.rejects.emplace_back(rejects[i].has_value() ? living_dex.size() + i : NO_POKEMON);
    }
    //  HOME may have fewer boxes than the living dex needs, when nothing is moved.
    while (plan.living_dex.size() < entries.size()){
        plan.living_dex.emplace_back(NO_POKEMON);
    }

    auto fits = [&](const LivingDexEntry& entry, size_t id){
        if (id == NO_POKEMON){
            return false;
        }
        const auto& pokemon = id < living_dex.size() ? living_dex[id] : rejects[id - living_dex.size()];
        return fits_living_dex_entry(entry, *pokemon, filter);
    };
    auto put_aside = [&](size_t slot){
        auto free_reject = std::find(plan.rejects.begin(), plan.rejects.end(), NO_POKEMON);
        if (free_reject != plan.rejects.end()){
            std::swap(plan.living_dex[slot], *free_reject);
            return true;
        }
        return false;
    };

    for (size_t i = 0; i < entries.size(); i++){
        //  In the living dex from this place on, then in the reject boxes.
        auto found = std::find_if(plan.living_dex.begin() + i, plan.living_dex.end(), [&](size_t id){
            return fits(entries[i], id);
        });
        if (found != plan.living_dex.end()){
            std::swap(plan.living_dex[i], *found);
            continue;
        }
        found = std::find_if(plan.rejects.begin(), plan.rejects.end(), [&](size_t id){
            return fits(entries[i], id);
        });
        if (found != plan.rejects.end()){
            std::swap(plan.living_dex[i], *found);
            continue;
        }

        //  Nothing for this place: what stands there goes out of the way.
        if (plan.living_dex[i] == NO_POKEMON || put_aside(i)){
            continue;
        }
        auto later = std::find(plan.living_dex.begin() + i + 1, plan.living_dex.end(), NO_POKEMON);
        if (later != plan.living_dex.end()){
            std::swap(plan.living_dex[i], *later);
            continue;
        }
        plan.enough_room = false;
        plan.rejects.emplace_back(plan.living_dex[i]);
        plan.living_dex[i] = NO_POKEMON;
    }

    for (size_t i = entries.size(); i < plan.living_dex.size(); i++){
        if (plan.living_dex[i] != NO_POKEMON && !put_aside(i)){
            break;
        }
    }
    return plan;
}


//  ---------------------------------------------------------------------
//  The report
//  ---------------------------------------------------------------------

const char* living_dex_region(uint16_t dex_number){
    static const std::pair<uint16_t, const char*> LAST_OF[] = {
        {(uint16_t)151, "Kanto"}, {(uint16_t)251, "Johto"}, {(uint16_t)386, "Hoenn"},
        {(uint16_t)493, "Sinnoh"}, {(uint16_t)649, "Unova"}, {(uint16_t)721, "Kalos"},
        {(uint16_t)809, "Alola"}, {(uint16_t)898, "Galar"}, {(uint16_t)905, "Hisui"},
        {(uint16_t)1025, "Paldea"},
    };
    for (const auto& region : LAST_OF){
        if (dex_number <= region.first){
            return region.second;
        }
    }
    return "Newer";
}

std::string LivingDexPlace::to_str() const{
    return "box " + std::to_string(box) + ", row " + std::to_string(row) + ", column " + std::to_string(column);
}
std::string places_to_str(const std::vector<LivingDexPlace>& places){
    if (places.empty()){
        return "";
    }
    if (places.size() == 1){
        return places[0].to_str();
    }
    std::string ret;
    for (size_t i = 0; i < places.size();){
        const LivingDexPlace& first = places[i];
        size_t end = i + 1;
        while (end < places.size() && places[end].box == first.box && places[end].row == first.row
            && places[end].column == places[end - 1].column + 1
        ){
            end++;
        }
        if (i == 0 || places[i - 1].box != first.box){
            ret += (i == 0 ? "box " : "; box ") + std::to_string(first.box) + ": ";
        }else{
            ret += ", ";
        }
        ret += "row " + std::to_string(first.row) + (end - i == 1 ? " column " : " columns ") + std::to_string(first.column);
        if (end - i > 1){
            ret += "-" + std::to_string(places[end - 1].column);
        }
        i = end;
    }
    return ret;
}


namespace{

//  Who stands where, as far as the program sees it.
struct Matching{
    std::vector<size_t> pokemon_of;     //  For each entry.
    std::vector<size_t> entry_of;       //  For each Pokemon.
};

class Matcher{
public:
    Matcher(
        const std::vector<LivingDexEntry>& entries,
        const std::vector<const CollectedPokemonInfo*>& pokemon,
        const LivingDexFilter& filter
    )
        : m_entries(entries)
        , m_pokemon(pokemon)
        , m_filter(filter)
        , m_matching{std::vector<size_t>(entries.size(), NO_POKEMON), std::vector<size_t>(pokemon.size(), NO_ENTRY)}
    {
        for (size_t id = 0; id < pokemon.size(); id++){
            if (pokemon[id] != nullptr){
                m_by_dex_number[pokemon[id]->national_dex_number].emplace_back(id);
            }
        }
    }

    //  Where the sorter puts them, except where the program can see that it is
    //  not the right one (a male Meowstic in the place of the female). Then the
    //  places without one look for one that stands in the wrong place, or that
    //  another place can do without. So a Pokemon that the player has is never
    //  called missing because of the order in which the sorter takes them.
    Matching run(const LivingDexPlan& plan){
        for (size_t i = 0; i < m_entries.size(); i++){
            const size_t id = plan.living_dex[i];
            if (id != NO_POKEMON && fits(i, id)){
                assign(i, id);
            }
        }
        for (size_t i = 0; i < m_entries.size(); i++){
            if (m_entries[i].nat_id != 0 && m_matching.pokemon_of[i] == NO_POKEMON){
                m_tried.clear();
                find_one(i);
            }
        }
        return std::move(m_matching);
    }

    bool fits(size_t entry, size_t id) const{
        return fits_as_far_as_seen(m_entries[entry], *m_pokemon[id], m_filter);
    }

private:
    void assign(size_t entry, size_t id){
        m_matching.pokemon_of[entry] = id;
        m_matching.entry_of[id] = entry;
    }
    bool find_one(size_t entry){
        const auto iter = m_by_dex_number.find(m_entries[entry].nat_id);
        if (iter == m_by_dex_number.end()){
            return false;
        }
        for (size_t id : iter->second){
            if (m_matching.entry_of[id] == NO_ENTRY && fits(entry, id)){
                assign(entry, id);
                return true;
            }
        }
        for (size_t id : iter->second){
            if (m_tried.contains(id) || !fits(entry, id)){
                continue;
            }
            m_tried.insert(id);
            if (find_one(m_matching.entry_of[id])){
                assign(entry, id);
                return true;
            }
        }
        return false;
    }

private:
    const std::vector<LivingDexEntry>& m_entries;
    const std::vector<const CollectedPokemonInfo*>& m_pokemon;
    const LivingDexFilter& m_filter;
    std::map<uint16_t, std::vector<size_t>> m_by_dex_number;
    std::set<size_t> m_tried;
    Matching m_matching;
};


//  One thing that counts: a place of the template, or several of which one is
//  enough because of the counting options.
struct Goal{
    std::vector<size_t> entries;
    bool any_gender = false;
    bool any_form = false;

    bool merged() const{ return any_gender || any_form; }
};

std::vector<Goal> make_goals(
    const std::vector<LivingDexEntry>& entries, const LivingDexCounting& counting, size_t& left_out
){
    std::vector<Goal> goals;
    std::map<std::string, size_t> goal_of_key;
    std::map<std::string, size_t> times_seen;
    std::map<uint16_t, size_t> first_goal;          //  By dex number.
    std::map<uint16_t, size_t> first_base_goal;
    std::vector<size_t> not_counted;

    auto add_goal = [&](size_t entry) -> size_t{
        goals.emplace_back();
        goals.back().entries.emplace_back(entry);
        first_goal.emplace(entries[entry].nat_id, goals.size() - 1);
        return goals.size() - 1;
    };

    //  The usual forms first: another form is added to them when one is enough.
    std::vector<size_t> order;
    for (bool others : {false, true}){
        for (size_t i = 0; i < entries.size(); i++){
            if (entries[i].nat_id != 0 && (form_kind(entries[i]) == FormKind::OTHER) == others){
                order.emplace_back(i);
            }
        }
    }

    for (size_t i : order){
        const LivingDexEntry& entry = entries[i];
        const FormKind kind = form_kind(entry);
        if ((kind == FormKind::REGIONAL && !counting.regional_forms) || (kind == FormKind::GIGANTAMAX && !counting.gigantamax)){
            not_counted.emplace_back(i);
            continue;
        }

        if (!counting.other_forms && kind == FormKind::OTHER){
            const auto base = first_base_goal.find(entry.nat_id);
            if (base != first_base_goal.end()){
                goals[base->second].entries.emplace_back(i);
                goals[base->second].any_form = true;
                continue;
            }
        }

        std::string key = std::to_string(entry.nat_id) + "|";
        if (counting.other_forms){
            //  A template may ask for the same one twice; then two are wanted.
            key += (kind == FormKind::BASE ? "" : entry.form_slug) + "|" + std::to_string(times_seen[entry.slug]++);
        }else if (kind == FormKind::REGIONAL || kind == FormKind::GIGANTAMAX){
            key += entry.form_slug.substr(0, entry.form_slug.find('-'));
        }
        const std::string gender = gender_name(wanted_gender(entry));
        if (counting.genders){
            key += "|" + gender;
        }

        const auto known = goal_of_key.find(key);
        if (known == goal_of_key.end()){
            const size_t goal = add_goal(i);
            goal_of_key.emplace(key, goal);
            if (kind == FormKind::BASE){
                first_base_goal.emplace(entry.nat_id, goal);
            }
            //  The only Unown of a style is any Unown, when one form is enough.
            goals[goal].any_form = !counting.other_forms && kind == FormKind::OTHER;
            continue;
        }
        Goal& goal = goals[known->second];
        const LivingDexEntry& first = entries[goal.entries[0]];
        goal.any_gender |= gender_name(wanted_gender(first)) != gender;
        goal.any_form |= first.form_slug != entry.form_slug && kind != FormKind::BASE;
        goal.entries.emplace_back(i);
    }

    //  A species always counts, also when a template only has a form of it that
    //  was left out.
    left_out = 0;
    for (size_t i : not_counted){
        if (first_goal.contains(entries[i].nat_id)){
            left_out++;
        }else{
            add_goal(i);
        }
    }
    return goals;
}

std::string goal_name(const std::vector<LivingDexEntry>& entries, const Goal& goal){
    const LivingDexEntry& first = entries[goal.entries[0]];
    std::vector<std::string> details;
    switch (form_kind(first)){
    case FormKind::BASE:
        break;
    case FormKind::REGIONAL:
    case FormKind::GIGANTAMAX:
        details.emplace_back(capitalized(
            goal.any_form ? first.form_slug.substr(0, first.form_slug.find('-')) : first.form_slug
        ));
        break;
    case FormKind::OTHER:
        if (!goal.any_form){
            details.emplace_back(capitalized(first.form_slug));
        }
        break;
    }
    if (goal.any_gender){
        details.emplace_back("male or female");
    }else if (wanted_gender(first) != StatsHuntGenderFilter::Any){
        details.emplace_back(gender_name(wanted_gender(first)));
    }
    if (goal.any_form){
        details.emplace_back("any form");
    }
    return with_details(species_name(first.species_slug), details);
}


std::string why_no_place(
    const CollectedPokemonInfo& pokemon, const LivingDexFilter& filter, bool species_wanted
){
    if (filter.check_ot_name && filter.ot_name != pokemon.ot_name){
        return pokemon.ot_name.empty()
            ? std::string("no OT name was read")
            : "another OT name (" + pokemon.ot_name + ")";
    }
    if (filter.shiny != pokemon.shiny){
        return pokemon.shiny ? "shiny, and Shiny Dex is off" : "not shiny, and Shiny Dex is on";
    }
    if (!species_wanted){
        return "this style has no place for the species";
    }
    std::string types = POKEMON_TYPE_SLUGS().get_string(pokemon.primary_type);
    if (pokemon.secondary_type != PokemonType::NONE){
        types += " and " + POKEMON_TYPE_SLUGS().get_string(pokemon.secondary_type);
    }
    return "this style has no place for this form (types that were read: " + types + ")";
}

}


LivingDexReport make_living_dex_report(const LivingDexReportInput& input){
    const std::vector<LivingDexEntry>& entries = input.entries;

    LivingDexReport report;
    std::vector<const CollectedPokemonInfo*> pokemon;
    for (const LivingDexSlots* boxes : {&input.living_dex, &input.rejects}){
        for (const auto& slot : *boxes){
            pokemon.emplace_back(slot.has_value() ? &*slot : nullptr);
            (slot.has_value() ? report.pokemon : report.empty_slots)++;
        }
    }
    const size_t box_size = BOX_ROWS * BOX_COLS;
    auto place_of_entry = [&](size_t entry){
        return place_in_box(input.first_box + entry / box_size, entry);
    };
    auto place_now = [&](size_t id){
        if (id < input.living_dex.size()){
            return place_of_entry(id);
        }
        const size_t slot = id - input.living_dex.size();
        return place_in_box(input.reject_boxes.at(slot / box_size), slot);
    };

    const LivingDexPlan plan = plan_living_dex(entries, input.living_dex, input.rejects, input.filter);
    report.enough_room = plan.enough_room;
    std::vector<size_t> sorted_to(pokemon.size(), NO_ENTRY);
    for (size_t i = 0; i < entries.size(); i++){
        if (plan.living_dex[i] != NO_POKEMON){
            sorted_to[plan.living_dex[i]] = i;
            report.places_filled++;
        }
    }

    //  The name of a Pokemon that counts for this entry, without a form that the
    //  program did not see: "Unown", not "Unown (A)".
    auto seen_name = [&](size_t i){
        const Look look = look_of(entries[i]);
        for (const std::vector<LivingDexEntry>* list : {&entries, &input.known_entries}){
            for (const LivingDexEntry& other : *list){
                if (form_kind(entries[i]) == FormKind::OTHER && other.form_slug != entries[i].form_slug
                    && looks_can_match(look, look_of(other))
                ){
                    return species_name(entries[i].species_slug);
                }
            }
        }
        return entry_name(entries[i]);
    };

    Matcher matcher(entries, pokemon, input.filter);
    const Matching matching = matcher.run(plan);
    for (size_t id : matching.pokemon_of){
        report.entry_have.emplace_back(id != NO_POKEMON);
    }

    //  One line for each goal; one line together for goals that look the same.
    const std::vector<Goal> goals = make_goals(entries, input.counting, report.entries_not_counted);
    std::map<Look, size_t> line_of_look;
    std::vector<bool> line_is_merged;
    for (const Goal& goal : goals){
        size_t line_index = report.lines.size();
        if (!goal.merged()){
            line_index = line_of_look.emplace(look_of(entries[goal.entries[0]]), line_index).first->second;
        }
        if (line_index == report.lines.size()){
            report.lines.emplace_back();
            report.lines.back().dex_number = entries[goal.entries[0]].nat_id;
            report.lines.back().name = goal_name(entries, goal);
            line_is_merged.emplace_back(goal.merged());
        }
        LivingDexLine& line = report.lines[line_index];
        line.entries.insert(line.entries.end(), goal.entries.begin(), goal.entries.end());
        line.wanted++;

        const auto there = std::find_if(goal.entries.begin(), goal.entries.end(), [&](size_t i){
            return matching.pokemon_of[i] != NO_POKEMON;
        });
        if (there == goal.entries.end()){
            line.waiting.emplace_back(place_of_entry(goal.entries[0]));
            continue;
        }
        line.have++;

        const size_t id = matching.pokemon_of[*there];
        if (sorted_to[id] != *there){
            LivingDexMisplaced misplaced;
            misplaced.name = seen_name(*there);
            misplaced.now = place_now(id);
            misplaced.sorted_to = sorted_to[id] == NO_ENTRY
                ? std::string("the reject boxes")
                : "the place of " + entry_name(entries[sorted_to[id]]) + " ("
                    + place_of_entry(sorted_to[id]).to_str() + ")";
            report.misplaced.emplace_back(std::move(misplaced));
        }
    }

    //  What the program cannot see, and why something is missing.
    for (size_t index = 0; index < report.lines.size(); index++){
        LivingDexLine& line = report.lines[index];
        const LivingDexEntry& first = entries[line.entries[0]];

        if (!line_is_merged[index]){
            std::set<std::string> seen;
            for (size_t i : line.entries){
                if (seen.insert(entries[i].form_slug).second){
                    line.forms.emplace_back(capitalized(entries[i].form_slug));
                }
            }
            if (line.forms.size() < 2){
                line.forms.clear();
                if (line.wanted > 1){
                    line.notes.emplace_back("This style has " + std::to_string(line.wanted) + " places for it.");
                }
            }else{
                line.form_is_seen = false;
                std::vector<std::string> details;
                if (first.has_gender_difference){
                    details.emplace_back(gender_name(wanted_gender(first)));
                }
                line.name = with_details(species_name(first.species_slug), details);
                if (line.forms.size() < line.wanted){
                    line.notes.emplace_back("This style has more than one place for some of them.");
                }
            }

            //  A male Pikachu also looks like the ones with a cap.
            std::vector<std::string> same;
            for (size_t other = 0; other < report.lines.size(); other++){
                if (other == index || line_is_merged[other] || report.lines[other].dex_number != line.dex_number){
                    continue;
                }
                for (size_t i : report.lines[other].entries){
                    if (looks_can_match(look_of(first), look_of(entries[i]))
                        && std::find(same.begin(), same.end(), entry_name(entries[i])) == same.end()
                    ){
                        same.emplace_back(entry_name(entries[i]));
                    }
                }
            }
            if (!same.empty()){
                line.form_is_seen = false;
                line.notes.emplace_back("The program cannot tell it apart from " + joined(same) + ".");
            }

            //  A style with one Unown calls it "A": the program does not see that.
            if (line.form_is_seen && form_kind(first) == FormKind::OTHER){
                std::set<std::string> others;
                for (const LivingDexEntry& known : input.known_entries){
                    if (known.form_slug != first.form_slug && looks_can_match(look_of(first), look_of(known))){
                        others.insert(known.form_slug);
                    }
                }
                if (!others.empty()){
                    line.form_is_seen = false;
                    line.name = species_name(first.species_slug);
                    line.notes.emplace_back(
                        "This style asks for the form " + capitalized(first.form_slug)
                        + ". The program cannot see which form it is: " + std::to_string(others.size())
                        + (others.size() == 1 ? " other form looks" : " other forms look") + " the same to it."
                    );
                }
            }
        }

        if (line.missing() != 0){
            for (size_t i : line.entries){
                if (matching.pokemon_of[i] != NO_POKEMON){
                    continue;
                }
                const size_t id = plan.living_dex[i];
                if (id != NO_POKEMON){
                    line.notes.emplace_back(
                        "Sorting puts one in this place that is not right: " + pokemon_name(*pokemon[id]) + "."
                    );
                }
                //  The only Venusaur is a Gigantamax one, and counts as the usual one.
                if (form_kind(entries[i]) != FormKind::GIGANTAMAX){
                    continue;
                }
                for (size_t other = 0; other < pokemon.size(); other++){
                    const size_t used_for = matching.entry_of[other];
                    if (used_for != NO_ENTRY && matcher.fits(i, other)
                        && form_kind(entries[used_for]) != FormKind::GIGANTAMAX
                    ){
                        line.notes.emplace_back("You have one, but it already counts for " + seen_name(used_for) + ".");
                        break;
                    }
                }
            }
        }

        report.wanted += line.wanted;
        report.have += line.have;
        if (!line.form_is_seen){
            report.have_form_not_seen += line.have;
        }
    }

    //  What no place needs.
    std::map<uint16_t, std::vector<size_t>> entries_by_dex_number;
    for (size_t i = 0; i < entries.size(); i++){
        if (entries[i].nat_id != 0){
            entries_by_dex_number[entries[i].nat_id].emplace_back(i);
        }
    }
    for (size_t id = 0; id < pokemon.size(); id++){
        if (pokemon[id] == nullptr || matching.entry_of[id] != NO_ENTRY){
            continue;
        }
        LivingDexLeftOver left_over;
        left_over.name = pokemon_name(*pokemon[id]);
        left_over.now = place_now(id);
        const auto species = entries_by_dex_number.find(pokemon[id]->national_dex_number);
        if (species != entries_by_dex_number.end()){
            const auto fit = std::find_if(species->second.begin(), species->second.end(), [&](size_t i){
                return matcher.fits(i, id);
            });
            if (fit != species->second.end()){
                left_over.why = "another " + seen_name(*fit);
                report.spare.emplace_back(std::move(left_over));
                continue;
            }
        }
        left_over.why = why_no_place(*pokemon[id], input.filter, species != entries_by_dex_number.end());
        report.no_place.emplace_back(std::move(left_over));
    }

    std::stable_sort(report.lines.begin(), report.lines.end(), [](const LivingDexLine& x, const LivingDexLine& y){
        return x.dex_number != y.dex_number ? x.dex_number < y.dex_number : x.entries[0] < y.entries[0];
    });
    for (const LivingDexLine& line : report.lines){
        const char* region = living_dex_region(line.dex_number);
        if (report.regions.empty() || report.regions.back().name != region){
            report.regions.emplace_back();
            report.regions.back().name = region;
        }
        report.regions.back().wanted += line.wanted;
        report.regions.back().have += line.have;
    }
    return report;
}


std::vector<size_t> reject_boxes_to_look_at(
    size_t first_box, size_t box_count,
    size_t first_reject_box, size_t reject_box_count,
    size_t capacity
){
    std::vector<size_t> boxes;
    for (size_t box = first_reject_box; box < first_reject_box + reject_box_count && box < capacity; box++){
        if (box < first_box || box >= first_box + box_count){
            boxes.emplace_back(box);
        }
    }
    return boxes;
}


}
}
}
