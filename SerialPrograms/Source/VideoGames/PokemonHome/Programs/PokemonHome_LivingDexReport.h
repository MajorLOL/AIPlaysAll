/*  Home Living Dex Report
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  What a living dex in HOME still misses, worked out from the boxes that the
 *  Living Dex sorter has read. Nothing here needs a console.
 *
 *  It never says more than the program can see: a Pokemon in a box is a dex
 *  number, types, a gender, shiny or not, Gigantamax or not, and an OT name.
 *  The letters of Unown all look the same to it, so those are counted together.
 *
 */

#ifndef PokemonAutomation_PokemonHome_LivingDexReport_H
#define PokemonAutomation_PokemonHome_LivingDexReport_H

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "Pokemon/Pokemon_CollectedPokemonInfo.h"
#include "Pokemon/Pokemon_Types.h"

namespace PokemonAutomation{

class Logger;
class JsonObject;
class JsonValue;

namespace NintendoSwitch{
namespace PokemonHome{


//  ---------------------------------------------------------------------
//  The template, and the rule of the sorter
//  ---------------------------------------------------------------------

//  One place of a living dex template. Dex number 0: a place that stays empty.
struct LivingDexEntry{
    std::string species_slug;
    std::string form_slug;
    uint16_t nat_id = 0;
    Pokemon::PokemonType primary_type = Pokemon::PokemonType::NONE;
    Pokemon::PokemonType secondary_type = Pokemon::PokemonType::NONE;
    std::string slug;
    bool has_gender_difference = false;
};

//  The entries of a template that validate_living_dex_template() accepted.
std::vector<LivingDexEntry> read_living_dex_template(const JsonValue& json, const std::string& path);

//  Which Pokemon may be in the living dex at all.
struct LivingDexFilter{
    bool shiny = false;             //  A shiny dex: only shiny ones. Else none of them.
    bool check_ot_name = false;
    std::string ot_name;            //  Normalized, as the reader gives it.
};

//  Whether the sorter puts this Pokemon in the place of this entry: OT name,
//  shiny, dex number, gender (where the entry has a gender difference), types,
//  Gigantamax.
bool fits_living_dex_entry(
    const LivingDexEntry& entry,
    const Pokemon::CollectedPokemonInfo& pokemon,
    const LivingDexFilter& filter
);


//  ---------------------------------------------------------------------
//  What the sorter makes of the boxes
//  ---------------------------------------------------------------------

using LivingDexSlots = std::vector<std::optional<Pokemon::CollectedPokemonInfo>>;

//  The boxes after sorting. Each place has the number of the slot that its
//  Pokemon comes from (the living dex slots first, the reject slots after them),
//  or NO_POKEMON.
struct LivingDexPlan{
    static constexpr size_t NO_POKEMON = (size_t)0 - 1;
    std::vector<size_t> living_dex;
    std::vector<size_t> rejects;
    //  False: the real sorter would stop, as it has no room to put a Pokemon
    //  aside. The plan goes on as if there were one reject box more.
    bool enough_room = true;
};

//  Does what the loop of BoxSorterLivingDex::program() does, step by step, but
//  moves nothing. Keep the two the same: the program compares them after a sort.
LivingDexPlan plan_living_dex(
    const std::vector<LivingDexEntry>& entries,
    const LivingDexSlots& living_dex, const LivingDexSlots& rejects,
    const LivingDexFilter& filter
);


//  ---------------------------------------------------------------------
//  The report
//  ---------------------------------------------------------------------

//  What counts for "have" and "missing". It changes nothing about the sorting.
struct LivingDexCounting{
    bool genders = true;            //  Off: the male or the female is enough.
    bool regional_forms = true;     //  Off: Alolan, Galarian, Hisuian and Paldean forms are left out.
    bool gigantamax = true;         //  Off: left out.
    bool other_forms = true;        //  Off: one of the other forms (letters, patterns, ...) is enough.
};

//  All numbers start at 1, as HOME shows them.
struct LivingDexPlace{
    size_t box = 0;
    size_t row = 0;
    size_t column = 0;
    std::string to_str() const;     //  "box 7, row 3, column 2"
};
//  "box 7: row 3 columns 2-6, row 4 columns 1-6; box 8: ..."
std::string places_to_str(const std::vector<LivingDexPlace>& places);

//  One thing that counts, or several that look the same to the program.
struct LivingDexLine{
    uint16_t dex_number = 0;
    std::string name;                       //  "Venusaur (female)", or "Unown" for all its letters.
    std::vector<size_t> entries;            //  The places of the template that it is about.
    size_t wanted = 0;
    size_t have = 0;
    std::vector<LivingDexPlace> waiting;    //  The places that are waiting for one, in order.

    //  Several forms that the program cannot tell apart ("A", "B", ...). Empty
    //  when the name says it all.
    std::vector<std::string> forms;
    //  False: "have" is only a count, the player has to look which forms they are.
    bool form_is_seen = true;
    std::vector<std::string> notes;

    size_t missing() const{ return wanted - have; }
};

//  A Pokemon that is there, but not in the place where the list counts it: the
//  sorter puts it somewhere else.
struct LivingDexMisplaced{
    std::string name;
    LivingDexPlace now;
    std::string sorted_to;
};

//  A Pokemon that no place needs.
struct LivingDexLeftOver{
    std::string name;
    LivingDexPlace now;
    std::string why;                        //  "spare Venusaur (male)", "shiny, ..."
};

struct LivingDexRegion{
    std::string name;
    size_t wanted = 0;
    size_t have = 0;
};

struct LivingDexReport{
    size_t wanted = 0;
    size_t have = 0;
    size_t have_form_not_seen = 0;          //  The part of "have" that is only a count.
    size_t entries_not_counted = 0;         //  Places left out by the counting options.
    size_t places_filled = 0;               //  Places that the sorter fills, counted or not.
    size_t pokemon = 0;
    size_t empty_slots = 0;
    bool enough_room = true;

    std::vector<LivingDexLine> lines;       //  By dex number.
    std::vector<LivingDexRegion> regions;   //  Those with something to count.
    std::vector<LivingDexMisplaced> misplaced;
    std::vector<LivingDexLeftOver> spare;
    std::vector<LivingDexLeftOver> no_place;
    std::vector<bool> entry_have;           //  For each entry of the template.

    //  Compared with the last time; empty when there is nothing to compare with.
    std::string compared_with;
    std::string not_compared_because;
    std::vector<std::string> fresh;         //  "Venusaur (female)", "2 more of Unown"
    std::vector<std::string> gone;
    size_t fresh_count = 0;
    size_t gone_count = 0;

    size_t missing() const{ return wanted - have; }
};

//  "Kanto" for 1 to 151, and so on. A regional form is under its species.
const char* living_dex_region(uint16_t dex_number);

struct LivingDexReportInput{
    const std::vector<LivingDexEntry>& entries;
    //  A template that knows all forms: it says that an Unown looks like 27
    //  others, also when the chosen template asks for only one. May be empty.
    const std::vector<LivingDexEntry>& known_entries;
    const LivingDexSlots& living_dex;
    const LivingDexSlots& rejects;
    size_t first_box;                       //  Of the living dex, from 0.
    std::vector<size_t> reject_boxes;       //  The box (from 0) of every 30 slots of "rejects".
    LivingDexFilter filter;
    LivingDexCounting counting;
};

LivingDexReport make_living_dex_report(const LivingDexReportInput& input);

//  The reject boxes to look at (from 0) when nothing is moved: those that HOME
//  has and that are not part of the living dex.
std::vector<size_t> reject_boxes_to_look_at(
    size_t first_box, size_t box_count,
    size_t first_reject_box, size_t reject_box_count,
    size_t capacity
);


//  ---------------------------------------------------------------------
//  The files
//  ---------------------------------------------------------------------

struct LivingDexListInfo{
    std::string style;                      //  As the option shows it.
    std::string made;                       //  "2026-12-27 15:30"
    LivingDexFilter filter;
    LivingDexCounting counting;
};

//  "1,182 of 1,427 (82.8%), 245 missing, 12 new since last time"
std::string living_dex_summary(const LivingDexReport& report);

std::string living_dex_report_to_html(const LivingDexReport& report, const LivingDexListInfo& info);
JsonObject living_dex_report_to_json(
    const LivingDexReport& report, const LivingDexListInfo& info,
    const std::vector<LivingDexEntry>& entries
);
//  Fills in what is new and what is gone since "previous", an earlier result of
//  living_dex_report_to_json().
void compare_with_previous(
    LivingDexReport& report, const LivingDexListInfo& info,
    const std::vector<LivingDexEntry>& entries,
    const JsonObject& previous
);

//  The two files of the list: <name>-list.html to read and <name>-list.json,
//  which remembers this time and the time before. They are in the folder of the
//  installation, next to the settings. A file that cannot be written is said in
//  the log; it never stops the sorting.
class LivingDexListFiles{
public:
    ~LivingDexListFiles();
    LivingDexListFiles(Logger& logger, const std::string& name);

    //  Compares, writes both files and the summary in the log. May be called
    //  again in the same run: the time before stays the run before this one.
    void write(
        LivingDexReport& report, const LivingDexListInfo& info,
        const std::vector<LivingDexEntry>& entries
    );

    const std::string& html_path() const{ return m_html_path; }
    const std::string& json_path() const{ return m_json_path; }

private:
    Logger& m_logger;
    std::string m_html_path;
    std::string m_json_path;
    std::unique_ptr<JsonObject> m_previous;
};


}
}
}
#endif
