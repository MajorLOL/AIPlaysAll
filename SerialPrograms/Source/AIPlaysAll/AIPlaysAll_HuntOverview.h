/*  AIPlaysAll Hunt Overview
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The page Goals and Catches on the tile of a game: which species the
 *  programs of this installation met, how many of those were shiny and how
 *  many are caught, and the player's own wish list. A hunt can stop only for
 *  the species of that list (AIPlaysAll_ShinyFilter.h).
 *
 *  What was met comes from AIPlaysAll_HuntLog.h, what is caught from the game's
 *  own part of the program (the table of the Auto Story). Nothing is read from
 *  the save of the game.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_HuntOverview_H
#define PokemonAutomation_AIPlaysAll_HuntOverview_H

#include <map>
#include <optional>
#include <set>
#include <string>
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Panels/OptionsPanel.h"
#include "AIPlaysAll_HuntLog.h"
#include "AIPlaysAll_ShinyFilter.h"

namespace PokemonAutomation{
class UnitTestDatabase;
namespace AIPlaysAll{


struct CaughtSpecies{
    int caught = 0;
    int shiny = 0;
};

//  The text of the page, as HTML in the language of the interface. "seen" and
//  "caught" go by slug. Without "caught" nothing is said of catches: no program
//  of the game keeps them.
std::string hunt_overview_html(
    const std::map<std::string, SpeciesLog>& seen,
    const std::optional<std::map<std::string, CaughtSpecies>>& caught,
    const std::set<std::string>& wishes
);


class HuntOverviewPanel : public OptionsPanelInstance, private ConfigOption::Listener{
public:
    ~HuntOverviewPanel();
    //  "game": as in HuntLog ("PokemonFRLG").
    HuntOverviewPanel(std::string game, std::optional<std::map<std::string, CaughtSpecies>> caught = std::nullopt);

    //  Nothing on this page has a default, and the wish list is not a setting.
    virtual void restore_defaults() override{}

private:
    //  The wish list changed: kept at once, a hunt may start next.
    virtual void on_config_value_changed(void* object) override;
    void show();

    const std::string m_game;
    const std::optional<std::map<std::string, CaughtSpecies>> m_caught;

    StaticTextOption HOW_TO;
    SpeciesTable WISHES;
    StaticTextOption OVERVIEW;
};


void add_tests_HuntOverview(UnitTestDatabase& database);


}
}
#endif
