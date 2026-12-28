/*  AIPlaysAll Arknights: a run of Integrated Strategies that begins with 2 Plans
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A run of Sarkaz's Furnaceside Fables (the fifth Integrated Strategies) can
 *  begin with a choice of three support rewards out of seven; one of them,
 *  "Ready your mind", gives 2 Plans. The game offers them only when the run
 *  before it cleared two floors, however it ended. So a new choice takes a run
 *  up to floor 3, which is then given up on the theme's page.
 *
 *  What is on the screen is read here by the words of the game's English text
 *  (version of December 2026). The pages of the theme, of the squad and of a
 *  run were seen in pictures of the game; the page of the rewards and the
 *  results of a run that is given up were not: those follow the text alone.
 *
 *  Experimental: not tried on a phone yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ArknightsStrategies_H
#define PokemonAutomation_AIPlaysAll_ArknightsStrategies_H

#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <QImage>
#include <QPoint>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_PhoneGame.h"

namespace PokemonAutomation{
    class StringSelectDatabase;
    class UnitTestDatabase;
namespace AIPlaysAll{
namespace Arknights{


//  The squads that a run can begin with, by their names on the cards.
const std::vector<QString>& strategy_squads();
//  The same names, to choose from.
std::shared_ptr<const StringSelectDatabase> strategy_squad_database();

//  The name of a floor of this theme, 1 to 8.
QString strategy_floor_name(int floor);
//  The floor that a run is on, by the bar at the top of its pages. Nothing: another page, or it was not read.
std::optional<int> strategy_floor(const PhoneGame::Screen& screen);


//  The page of the theme itself.
struct StrategyTheme{
    //  A run is under way: Continue and Abandon are there in place of Explore.
    bool under_way = false;
    //  The floor that run is on. Nothing: it was not read.
    std::optional<int> floor;
    //  Explore, or Continue.
    PhoneGame::Found go;
};
//  Nothing: another page.
std::optional<StrategyTheme> strategy_theme(const PhoneGame::Screen& screen);
//  The same. When the floor was not read, the small text beside Continue is read once more by itself.
std::optional<StrategyTheme> strategy_theme(PhoneGame::Host& host, const PhoneGame::Screen& screen);


//  The pages before the first floor.
enum class StrategyStart{
    NONE,
    SQUAD,          //  Select Squad
    REWARD,         //  Select Support Reward
    RECRUITS,       //  Selected Recruitment Set: there is no reward before it, or it was chosen
};
StrategyStart strategy_start(const PhoneGame::Screen& screen);

struct StrategyRewards{
    //  Which of them were read, by their names in the game.
    QStringList names;
    //  "Ready your mind", or its text (Gain 2 Plans).
    std::optional<PhoneGame::Found> plans;
    //  All three were read, or the one that is looked for: a page that was read in part does not say what is not there.
    bool sure() const{ return plans || names.size() >= 3; }
};
StrategyRewards strategy_rewards(const PhoneGame::Screen& screen);

//  The red button at the top left, which leaves a run for the page of the theme. The run is kept.
std::optional<QPoint> strategy_exit(const QImage& picture);


void add_tests_ArknightsStrategies(UnitTestDatabase& database);


}
}
}
#endif
