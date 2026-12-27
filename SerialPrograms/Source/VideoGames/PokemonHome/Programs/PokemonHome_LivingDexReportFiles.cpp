/*  Home Living Dex Report: the files
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The page to read, the JSON that remembers the last time, and the summary.
 *
 */

#include <algorithm>
#include <exception>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Filesystem/FileIO.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/PrettyPrint.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "PokemonHome_LivingDexReport.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonHome{


namespace{

//  Rounded down: 100% is only for a complete list.
std::string percent_text(size_t have, size_t wanted){
    if (have >= wanted){
        return "100%";
    }
    const size_t permille = have * 1000 / wanted;
    return std::to_string(permille / 10) + "." + std::to_string(permille % 10) + "%";
}
std::string have_text(size_t have, size_t wanted){
    return tostr_u_commas(have) + " of " + tostr_u_commas(wanted);
}

std::vector<std::string> not_counted_texts(const LivingDexCounting& counting){
    std::vector<std::string> ret;
    if (!counting.genders){
        ret.emplace_back("the male or the female is enough");
    }
    if (!counting.regional_forms){
        ret.emplace_back("regional forms do not count");
    }
    if (!counting.gigantamax){
        ret.emplace_back("Gigantamax does not count");
    }
    if (!counting.other_forms){
        ret.emplace_back("one of the other forms is enough");
    }
    return ret;
}

std::string joined(const std::vector<std::string>& parts, const char* separator){
    std::string ret;
    for (const std::string& part : parts){
        ret += ret.empty() ? part : separator + part;
    }
    return ret;
}

}


std::string living_dex_summary(const LivingDexReport& report){
    std::string text = have_text(report.have, report.wanted) + " (" + percent_text(report.have, report.wanted) + ")";
    text += report.missing() == 0 ? ", complete" : ", " + tostr_u_commas(report.missing()) + " missing";
    if (!report.compared_with.empty()){
        text += ", " + tostr_u_commas(report.fresh_count) + " new since last time";
        if (report.gone_count != 0){
            text += ", " + tostr_u_commas(report.gone_count) + " no longer there";
        }
    }
    return text;
}


//  ---------------------------------------------------------------------
//  JSON
//  ---------------------------------------------------------------------

namespace{

JsonArray left_overs_to_json(const std::vector<LivingDexLeftOver>& left_overs){
    JsonArray array;
    for (const LivingDexLeftOver& left_over : left_overs){
        JsonObject obj;
        obj["name"] = left_over.name;
        obj["place"] = left_over.now.to_str();
        obj["why"] = left_over.why;
        array.push_back(std::move(obj));
    }
    return array;
}

}

JsonObject living_dex_report_to_json(
    const LivingDexReport& report, const LivingDexListInfo& info,
    const std::vector<LivingDexEntry>& entries
){
    JsonObject ret;
    ret["made"] = info.made;
    ret["style"] = info.style;
    ret["shiny_dex"] = info.filter.shiny;
    ret["ot_name"] = info.filter.check_ot_name ? info.filter.ot_name : std::string();

    JsonObject counted;
    counted["genders"] = info.counting.genders;
    counted["regional_forms"] = info.counting.regional_forms;
    counted["gigantamax"] = info.counting.gigantamax;
    counted["other_forms"] = info.counting.other_forms;
    ret["counted"] = std::move(counted);

    ret["wanted"] = report.wanted;
    ret["have"] = report.have;
    ret["have_form_not_seen"] = report.have_form_not_seen;
    ret["missing"] = report.missing();

    JsonArray regions;
    for (const LivingDexRegion& region : report.regions){
        JsonObject obj;
        obj["name"] = region.name;
        obj["wanted"] = region.wanted;
        obj["have"] = region.have;
        regions.push_back(std::move(obj));
    }
    ret["regions"] = std::move(regions);

    JsonArray missing;
    for (const LivingDexLine& line : report.lines){
        if (line.missing() == 0){
            continue;
        }
        JsonObject obj;
        obj["dex_number"] = line.dex_number;
        obj["name"] = line.name;
        obj["wanted"] = line.wanted;
        obj["have"] = line.have;
        obj["places"] = places_to_str(line.waiting);
        if (!line.forms.empty()){
            JsonArray forms;
            for (const std::string& form : line.forms){
                forms.push_back(form);
            }
            obj["forms_that_look_the_same"] = std::move(forms);
        }
        if (!line.notes.empty()){
            obj["note"] = joined(line.notes, " ");
        }
        missing.push_back(std::move(obj));
    }
    ret["missing_list"] = std::move(missing);

    //  Every place of the template in its order: what the next run compares with.
    JsonArray places;
    for (size_t i = 0; i < entries.size(); i++){
        JsonObject obj;
        obj["slug"] = entries[i].slug;
        obj["have"] = (bool)report.entry_have[i];
        places.push_back(std::move(obj));
    }
    ret["template_places"] = std::move(places);

    ret["spare"] = left_overs_to_json(report.spare);
    ret["no_place"] = left_overs_to_json(report.no_place);
    return ret;
}

void compare_with_previous(
    LivingDexReport& report, const LivingDexListInfo& info,
    const std::vector<LivingDexEntry>& entries,
    const JsonObject& previous
){
    report.compared_with.clear();
    report.not_compared_because.clear();
    report.fresh.clear();
    report.gone.clear();
    report.fresh_count = 0;
    report.gone_count = 0;

    const JsonArray* places = previous.get_array("template_places");
    const std::string* made = previous.get_string("made");
    if (places == nullptr || made == nullptr){
        report.not_compared_because = "the last list cannot be read";
        return;
    }
    if (previous.get_boolean_default("shiny_dex") != info.filter.shiny
        || previous.get_string_default("ot_name") != (info.filter.check_ot_name ? info.filter.ot_name : std::string())
    ){
        report.not_compared_because = "the last list was for another shiny or OT name setting";
        return;
    }
    std::vector<bool> had;
    bool same_template = places->size() == entries.size();
    for (size_t i = 0; same_template && i < entries.size(); i++){
        const JsonObject* place = (*places)[i].to_object();
        same_template = place != nullptr && place->get_string_default("slug") == entries[i].slug;
        had.emplace_back(same_template && place->get_boolean_default("have"));
    }
    if (!same_template){
        report.not_compared_because = "the last list was for another style";
        return;
    }

    report.compared_with = *made;
    for (const LivingDexLine& line : report.lines){
        //  Counted again with the choices of now, so that another choice does not
        //  look like a catch. Several places, one wanted: one of them was enough.
        size_t before = 0;
        for (size_t i : line.entries){
            before += had[i] ? 1 : 0;
        }
        before = std::min(before, line.wanted);
        if (before == line.have){
            continue;
        }
        const size_t count = before < line.have ? line.have - before : before - line.have;
        const std::string name = line.wanted == 1 ? line.name : line.name + ", " + std::to_string(count) + (count == 1 ? " form" : " forms");
        if (before < line.have){
            report.fresh.emplace_back(name);
            report.fresh_count += count;
        }else{
            report.gone.emplace_back(name);
            report.gone_count += count;
        }
    }
}


//  ---------------------------------------------------------------------
//  The page
//  ---------------------------------------------------------------------

namespace{

std::string escaped(const std::string& text){
    std::string ret;
    for (char ch : text){
        switch (ch){
        case '&':   ret += "&amp;"; break;
        case '<':   ret += "&lt;"; break;
        case '>':   ret += "&gt;"; break;
        case '"':   ret += "&quot;"; break;
        default:    ret += ch;
        }
    }
    return ret;
}
std::string dex_number_text(uint16_t number){
    const std::string digits = std::to_string(number);
    return "#" + std::string(digits.size() < 4 ? 4 - digits.size() : 0, '0') + digits;
}
std::string meter(size_t have, size_t wanted){
    const size_t permille = wanted == 0 ? 1000 : have * 1000 / wanted;
    return "<div class=\"meter\"><i style=\"width:" + std::to_string(permille / 10) + "." + std::to_string(permille % 10) + "%\"></i></div>";
}
std::string names_list(const std::vector<std::string>& names){
    std::string ret = "<ul class=\"names\">\n";
    for (const std::string& name : names){
        ret += "<li>" + escaped(name) + "</li>\n";
    }
    return ret + "</ul>\n";
}
std::string left_over_table(const std::vector<LivingDexLeftOver>& left_overs, const char* why){
    std::string ret = std::string("<table><tr><th>Pok&eacute;mon</th><th>Where it is now</th><th>") + why + "</th></tr>\n";
    for (const LivingDexLeftOver& left_over : left_overs){
        ret += "<tr><td>" + escaped(left_over.name) + "</td><td>" + escaped(left_over.now.to_str())
            + "</td><td>" + escaped(left_over.why) + "</td></tr>\n";
    }
    return ret + "</table>\n";
}

const char STYLE[] =
    "<style>\n"
    ":root{color-scheme:light dark;--page:#f6f6f6;--card:#fff;--ink:#191919;--soft:#666;--line:#e2e2e2;--fill:#257de0;--track:#cce3fd}\n"
    "@media (prefers-color-scheme:dark){:root{--page:#101010;--card:#191919;--ink:#efefef;--soft:#9c9c9c;--line:#333;--fill:#338ced;--track:#0e3d7e}}\n"
    "body{background:var(--page);color:var(--ink);font:15px/1.5 system-ui,sans-serif;margin:0}\n"
    "main{max-width:960px;margin:0 auto;padding:24px 16px 64px}\n"
    "h1{font-size:26px;margin:0}h2{font-size:19px;margin:36px 0 8px}h3{font-size:15px;margin:20px 0 6px}\n"
    "h3 span,.soft{color:var(--soft);font-weight:normal}p{margin:6px 0}\n"
    ".tiles{display:flex;flex-wrap:wrap;gap:12px;margin:18px 0}\n"
    ".tile{background:var(--card);border:1px solid var(--line);border-radius:8px;padding:12px 16px;flex:1 1 170px}\n"
    ".tile b{display:block;font-size:28px;line-height:1.25}\n"
    ".meter{background:var(--track);border-radius:4px;height:8px;min-width:90px;overflow:hidden}\n"
    ".meter i{background:var(--fill);border-radius:4px;display:block;height:100%}\n"
    ".tile .meter{margin-top:8px}\n"
    "table{background:var(--card);border:1px solid var(--line);border-collapse:collapse;width:100%}\n"
    "th,td{border-bottom:1px solid var(--line);padding:5px 10px;text-align:left;vertical-align:top}\n"
    "th{color:var(--soft);font-size:13px;font-weight:600}td.n{color:var(--soft);white-space:nowrap}a{color:var(--fill)}\n"
    "td small{color:var(--soft);display:block;font-size:13px}td.bar{width:35%;vertical-align:middle}\n"
    ".note{border-left:4px solid var(--fill);background:var(--card);padding:8px 14px;margin:14px 0}\n"
    ".dex th:first-child{width:56px}.dex th:last-child{width:38%}.names{columns:3 220px;margin:0;padding-left:20px}summary{cursor:pointer;margin:6px 0}\n"
    "</style>\n";

}

std::string living_dex_report_to_html(const LivingDexReport& report, const LivingDexListInfo& info){
    std::string page =
        "<!DOCTYPE html>\n<html lang=\"en\"><head><meta charset=\"utf-8\">\n"
        "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">\n"
        "<title>Living dex: " + have_text(report.have, report.wanted) + "</title>\n";
    page += STYLE;
    page += "</head><body><main>\n<h1>Living dex in Pok&eacute;mon HOME</h1>\n<p class=\"soft\">"
        + escaped(info.style)
        + (info.filter.shiny ? " &middot; shiny dex" : "")
        + (info.filter.check_ot_name ? " &middot; only OT name " + escaped(info.filter.ot_name) : "")
        + " &middot; made " + escaped(info.made) + "</p>\n";

    page += "<div class=\"tiles\">\n<div class=\"tile\">You have<b>" + percent_text(report.have, report.wanted) + "</b>"
        + have_text(report.have, report.wanted) + meter(report.have, report.wanted) + "</div>\n"
        + "<div class=\"tile\">Missing<b>" + tostr_u_commas(report.missing()) + "</b></div>\n";
    if (!report.compared_with.empty()){
        page += "<div class=\"tile\">New since last time<b>" + tostr_u_commas(report.fresh_count) + "</b>"
            + (report.gone_count == 0 ? "" : tostr_u_commas(report.gone_count) + " no longer there<br>")
            + "<span class=\"soft\">since " + escaped(report.compared_with) + "</span></div>\n";
    }
    page += "</div>\n";

    if (report.have_form_not_seen != 0){
        page += "<div class=\"note\"><b>" + tostr_u_commas(report.have_form_not_seen)
            + " of these are counted, but not checked.</b> The program sees the dex number, types, gender, shiny, "
            "Gigantamax and OT name of a Pok&eacute;mon. Forms that only differ in something else (the letters of Unown, "
            "the patterns of Vivillon) look the same to it: it can count them, but two of the same count as two. "
            "<a href=\"#same\">Look at these yourself.</a></div>\n";
    }
    const std::vector<std::string> not_counted = not_counted_texts(info.counting);
    if (!not_counted.empty()){
        page += "<p class=\"soft\">Your choice for this list: " + escaped(joined(not_counted, "; ")) + ". The sorting stays the same.</p>\n";
    }
    if (!report.not_compared_because.empty()){
        page += "<p class=\"soft\">Not compared with the last time: " + escaped(report.not_compared_because) + ".</p>\n";
    }

    page += "<h2>By region</h2>\n<p class=\"soft\">A regional form is under the region of its species: an Alolan Raichu is in Kanto.</p>\n<table><tr><th>Region</th><th>Have</th><th>Missing</th><th></th></tr>\n";
    for (const LivingDexRegion& region : report.regions){
        page += "<tr><td>" + region.name + "</td><td>" + have_text(region.have, region.wanted) + "</td><td>"
            + (region.have == region.wanted ? std::string("complete") : tostr_u_commas(region.wanted - region.have))
            + "</td><td class=\"bar\">" + meter(region.have, region.wanted) + "</td></tr>\n";
    }
    page += "</table>\n";

    if (!report.fresh.empty()){
        page += "<h2>New since last time</h2>\n" + names_list(report.fresh);
    }
    if (!report.gone.empty()){
        page += "<h2>No longer there</h2>\n" + names_list(report.gone);
    }

    page += "<h2>Missing</h2>\n";
    if (report.missing() == 0){
        page += "<p>Nothing. Every place has a Pok&eacute;mon that fits.</p>\n";
    }
    for (const LivingDexRegion& region : report.regions){
        if (region.have == region.wanted){
            continue;
        }
        page += "<h3>" + region.name + " <span>" + tostr_u_commas(region.wanted - region.have)
            + " missing</span></h3>\n<table class=\"dex\"><tr><th>No.</th><th>Pok&eacute;mon</th><th>Its place</th></tr>\n";
        for (const LivingDexLine& line : report.lines){
            if (line.missing() == 0 || region.name != living_dex_region(line.dex_number)){
                continue;
            }
            page += "<tr><td class=\"n\">" + dex_number_text(line.dex_number) + "</td><td>" + escaped(line.name);
            if (line.wanted > 1){
                page += " &ndash; " + std::to_string(line.missing()) + " of " + std::to_string(line.wanted);
            }
            if (!line.forms.empty()){
                page += "<small>The program cannot tell these forms apart: " + escaped(joined(line.forms, ", ")) + "</small>";
            }
            for (const std::string& note : line.notes){
                page += "<small>" + escaped(note) + "</small>";
            }
            page += "</td><td>" + escaped(places_to_str(line.waiting)) + "</td></tr>\n";
        }
        page += "</table>\n";
    }

    if (!report.misplaced.empty()){
        page += "<h2>There, but not in the right place</h2>\n<p>You have these, so they count. "
            "The sorting takes the first Pok&eacute;mon that fits and puts them somewhere else; swap them by hand.</p>\n"
            "<table><tr><th>Pok&eacute;mon</th><th>Where it is now</th><th>Sorting puts it in</th></tr>\n";
        for (const LivingDexMisplaced& misplaced : report.misplaced){
            page += "<tr><td>" + escaped(misplaced.name) + "</td><td>" + escaped(misplaced.now.to_str())
                + "</td><td>" + escaped(misplaced.sorted_to) + "</td></tr>\n";
        }
        page += "</table>\n";
    }

    if (report.have_form_not_seen != 0){
        page += "<h2 id=\"same\">Counted, but not checked</h2>\n<p>The program cannot tell these apart, "
            "so look in the boxes yourself which ones you have.</p>\n"
            "<table class=\"dex\"><tr><th>No.</th><th>Pok&eacute;mon</th><th>Have</th></tr>\n";
        for (const LivingDexLine& line : report.lines){
            if (line.form_is_seen || line.have == 0){
                continue;
            }
            page += "<tr><td class=\"n\">" + dex_number_text(line.dex_number) + "</td><td>" + escaped(line.name);
            if (!line.forms.empty()){
                page += "<small>" + escaped(joined(line.forms, ", ")) + "</small>";
            }
            for (const std::string& note : line.notes){
                page += "<small>" + escaped(note) + "</small>";
            }
            page += "</td><td>" + have_text(line.have, line.wanted) + "</td></tr>\n";
        }
        page += "</table>\n";
    }

    if (!report.spare.empty()){
        page += "<h2>Spare</h2>\n<details><summary>" + tostr_u_commas(report.spare.size())
            + " that fit a place which has one already</summary>\n" + left_over_table(report.spare, "Same as") + "</details>\n";
    }
    if (!report.no_place.empty()){
        page += "<h2>No place in this living dex</h2>\n<details><summary>" + tostr_u_commas(report.no_place.size())
            + " that fit no place</summary>\n" + left_over_table(report.no_place, "Why") + "</details>\n";
    }

    page += "<p class=\"soft\" style=\"margin-top:36px\">Made by AIPlaysAll from what it read in "
        + tostr_u_commas(report.pokemon) + " Pok&eacute;mon and " + tostr_u_commas(report.empty_slots)
        + " empty places. A Pok&eacute;mon in a box that was not looked at is not in this list.</p>\n</main></body></html>\n";
    return page;
}


//  ---------------------------------------------------------------------
//  Writing them
//  ---------------------------------------------------------------------

LivingDexListFiles::~LivingDexListFiles() = default;
LivingDexListFiles::LivingDexListFiles(Logger& logger, const std::string& name)
    : m_logger(logger)
{
    const bool blank = name.find_first_not_of(" \t\r\n") == std::string::npos;
    const std::string base = (
        Filesystem::Path(USER_FILE_PATH()) / Filesystem::Path(blank ? std::string("living_dex_order") : name)
    ).string();
    m_html_path = base + "-list.html";
    m_json_path = base + "-list.json";

    if (!Filesystem::exists(Filesystem::Path(m_json_path))){
        return;
    }
    try{
        JsonValue json = load_json_file(m_json_path);
        m_previous = std::make_unique<JsonObject>(std::move(json.to_object_throw(m_json_path)));
    }catch (const Exception& e){
        m_logger.log("The last list cannot be read, so there is nothing to compare with: " + e.message(), COLOR_ORANGE);
    }
}

void LivingDexListFiles::write(
    LivingDexReport& report, const LivingDexListInfo& info,
    const std::vector<LivingDexEntry>& entries
){
    if (m_previous){
        compare_with_previous(report, info, entries, *m_previous);
    }

    m_logger.log("Living dex: " + living_dex_summary(report) + ".", COLOR_BLUE);
    std::string text = "By region:";
    for (const LivingDexRegion& region : report.regions){
        text += "\n" + region.name + ": " + have_text(region.have, region.wanted);
    }
    m_logger.log(text);
    if (report.have_form_not_seen != 0){
        m_logger.log(
            tostr_u_commas(report.have_form_not_seen) + " of these are counted, but not checked: they have forms that the "
            "program cannot tell apart, such as the letters of Unown. The list says which.",
            COLOR_ORANGE
        );
    }
    //  A few are nice to read here; for hundreds there is the page.
    if (report.missing() != 0 && report.missing() <= 30){
        text = "Missing:";
        for (const LivingDexLine& line : report.lines){
            if (line.missing() != 0){
                text += "\n" + dex_number_text(line.dex_number) + " " + line.name
                    + (line.wanted == 1 ? "" : ", " + std::to_string(line.missing()) + " of " + std::to_string(line.wanted))
                    + ": " + places_to_str(line.waiting);
            }
        }
        m_logger.log(text);
    }
    if (!report.not_compared_because.empty()){
        m_logger.log("Not compared with the last time: " + report.not_compared_because + ".");
    }

    try{
        string_to_file(m_html_path, living_dex_report_to_html(report, info));
        JsonObject json = living_dex_report_to_json(report, info, entries);
        if (m_previous){
            //  One time before is enough: without its own time before, and without
            //  the lists that only say where something was.
            JsonObject previous;
            for (const auto& item : *m_previous){
                if (item.first != "previous" && item.first != "spare" && item.first != "no_place"){
                    previous[item.first] = item.second.clone();
                }
            }
            json["previous"] = std::move(previous);
        }
        json.dump(m_json_path);
        m_logger.log("The list of what is missing (open it in a browser): " + m_html_path, COLOR_BLUE);
    }catch (const Exception& e){
        m_logger.log("The list could not be saved: " + e.message(), COLOR_RED);
    }
}


}
}
}
