/*  AIPlaysAll Hunt Overview
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <vector>
#include <QString>
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Pokemon/Resources/Pokemon_PokemonNames.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_HuntOverview.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

QString shown_name(const std::string& slug){
    const Pokemon::PokemonNames* names = Pokemon::get_pokemon_name_nothrow(slug);
    return QString::fromStdString(names != nullptr ? names->display_name() : slug).toHtmlEscaped();
}
QString shown_number(uint64_t count){
    return QString::fromStdString(tostr_u_commas((int64_t)count));
}

struct Line{
    QString name;
    uint64_t seen = 0;
    uint64_t shiny = 0;
    int caught = 0;
    bool wished = false;
};

}

std::string hunt_overview_html(
    const std::map<std::string, SpeciesLog>& seen,
    const std::map<std::string, CaughtSpecies>& caught,
    const std::set<std::string>& wishes
){
    std::map<std::string, Line> lines;
    uint64_t met = 0;
    uint64_t met_shiny = 0;
    int kinds_caught = 0;
    for (const auto& item : seen){
        Line& line = lines[item.first];
        line.seen = item.second.seen;
        line.shiny = item.second.shiny;
        met += item.second.seen;
        met_shiny += item.second.shiny;
    }
    for (const auto& item : caught){
        if (item.second.caught > 0 || item.second.shiny > 0){
            Line& line = lines[item.first];
            line.caught = std::max(item.second.caught, item.second.shiny);
            line.shiny = std::max<uint64_t>(line.shiny, (uint64_t)item.second.shiny);
            kinds_caught++;
        }
    }
    int wishes_done = 0;
    for (const std::string& slug : wishes){
        Line& line = lines[slug];
        line.wished = true;
        wishes_done += line.shiny > 0 ? 1 : 0;
    }
    if (lines.empty()){
        return tr_ui("Nothing met yet. The hunts and the Auto Story fill this page.").toStdString();
    }

    std::vector<Line> sorted;
    for (auto& item : lines){
        item.second.name = shown_name(item.first);
        sorted.emplace_back(std::move(item.second));
    }
    std::sort(sorted.begin(), sorted.end(), [](const Line& x, const Line& y){
        if (x.wished != y.wished){
            return x.wished;
        }
        return x.seen != y.seen ? x.seen > y.seen : x.name < y.name;
    });

    QString text = "<b>" + tr_ui("Met: %1 Pokémon of %2 species, %3 shiny. Caught: %4 species.").arg(
        shown_number(met), QString::number(seen.size()), shown_number(met_shiny), QString::number(kinds_caught)
    ) + "</b>";
    if (!wishes.empty()){
        text += "<br>" + tr_ui("Wish list: a shiny of %1 of the %2 species.").arg(
            QString::number(wishes_done), QString::number(wishes.size())
        );
    }
    text += "<br><br><table cellpadding=\"4\"><tr><th align=\"left\">" + tr_ui("Species") +
        "</th><th align=\"right\">" + tr_ui("Met") +
        "</th><th align=\"right\">" + tr_ui("Shiny") +
        "</th><th align=\"right\">" + tr_ui("Caught") + "</th></tr>";
    for (const Line& line : sorted){
        text += "<tr><td>" + (line.wished ? "<b>" + line.name + " \u2605</b>" : line.name) +
            "</td><td align=\"right\">" + (line.seen > 0 ? shown_number(line.seen) : QString("-")) +
            "</td><td align=\"right\">" + (line.shiny > 0 ? shown_number(line.shiny) : QString("-")) +
            "</td><td align=\"right\">" + (line.caught > 0 ? QString::number(line.caught) : QString("-")) + "</td></tr>";
    }
    text += "</table>";
    return text.toStdString();
}


HuntOverviewPanel::HuntOverviewPanel(std::string game, std::map<std::string, CaughtSpecies> caught)
    : m_game(std::move(game))
    , m_caught(std::move(caught))
    , HOW_TO(
        "What the programs of this installation met and caught. A species is counted when a hunt reads its name: set "
        "the game language on the page of the hunt. The catches are those of the Auto Story."
        "<br><br>"
        "Put the shinies that you still want in the wish list. A hunt with \"Stop for: Only my wish list\" runs from "
        "every other shiny."
    )
    , WISHES("<b>My wish list:</b>", LockMode::UNLOCK_WHILE_RUNNING, false)
    , OVERVIEW("")
{
    WISHES.set_species(HuntLog::instance().wishes(m_game));
    show();

    PA_ADD_STATIC(HOW_TO);
    PA_ADD_STATIC(WISHES);
    PA_ADD_STATIC(OVERVIEW);

    WISHES.add_listener(*this);
}
HuntOverviewPanel::~HuntOverviewPanel(){
    WISHES.remove_listener(*this);
}
void HuntOverviewPanel::on_config_value_changed(void* object){
    HuntLog::instance().set_wishes(m_game, WISHES.species());
    HuntLog::instance().save(true);
    show();
}
void HuntOverviewPanel::show(){
    OVERVIEW.set_text(hunt_overview_html(HuntLog::instance().species(m_game), m_caught, WISHES.species()));
}



namespace{

class Test_HuntOverview : public UnitTest{
public:
    Test_HuntOverview()
        : UnitTest("AIPlaysAll::HuntOverview")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        if (hunt_overview_html({}, {}, {}).find("<table") != std::string::npos){
            return "A page with nothing on it has a table.";
        }
        std::map<std::string, SpeciesLog> seen;
        seen["pidgey"].seen = 1234;
        seen["rattata"].seen = 5;
        seen["rattata"].shiny = 1;
        const std::map<std::string, CaughtSpecies> caught{{"pidgey", {2, 0}}, {"eevee", {1, 1}}, {"abra", {0, 0}}};
        const std::string page = hunt_overview_html(seen, caught, {"scyther", "eevee"});

        //  The wishes first, then by how often it was met. Abra has nothing.
        size_t at = 0;
        for (const char* name : {"<b>Eevee", "<b>Scyther", ">Pidgey<", ">1,234<", ">Rattata<"}){
            const size_t next = page.find(name, at);
            if (next == std::string::npos){
                return std::string(name) + " is not in its place: " + page;
            }
            at = next;
        }
        if (page.find("Abra") != std::string::npos){
            return "A species that was never met is on the page.";
        }

        //  A wish that is added on the page is there for a hunt that starts next.
        const std::string game = "Test:HuntOverview";
        {
            HuntOverviewPanel panel(game, {});
            if (!HuntLog::instance().wishes(game).empty()){
                return "The wish list was not empty at first.";
            }
        }
        HuntLog::instance().set_wishes(game, {"abra"});
        {
            HuntOverviewPanel panel(game, {});
            panel.restore_defaults();
            if (HuntLog::instance().wishes(game) != std::set<std::string>{"abra"}){
                return "Another button of the page took the wishes away.";
            }
        }
        HuntLog::instance().set_wishes(game, {});
        return true;
    }
};

}

void add_tests_HuntOverview(UnitTestDatabase& database){
    database.add<Test_HuntOverview>();
}


}
}
