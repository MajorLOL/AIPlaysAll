/*  AIPlaysAll Arknights: battles written down as lines of text
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A script says what to do in a battle, one order a line (docs/ARKNIGHTS-SCRIPTS.md):
 *
 *      stage 1-7
 *      deploy Myrtle 4,3 right
 *      at 6 kills: deploy "Ch'en the Holungday" 5,3 up
 *      skill Myrtle
 *
 *  The program Battle Script plays it, and AI Plays gives its orders in the same
 *  words.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ArknightsScript_H
#define PokemonAutomation_AIPlaysAll_ArknightsScript_H

#include <optional>
#include <vector>
#include <QPointF>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_ArknightsMap.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{


enum class Facing{
    UP,
    DOWN,
    LEFT,
    RIGHT,
};

struct Order{
    enum class Kind{
        KILLS,          //  wait until so many enemies are down
        COST,           //  wait until there is so much DP
        WAIT,           //  wait so many seconds
        DEPLOY,         //  an operator or a device from the bar
        SKILL,          //  wait until it is ready, and use it
        KEEP_SKILL,     //  from now on, each time it is ready
        RETREAT,
        SPEED,          //  1 or 2
        TOUCH_WORDS,    //  touch what says this, once it is there
        TOUCH_PLACE,
        SWIPE,
        SEE_WORDS,      //  wait until the screen says this
        END,            //  wait until the battle is over
    };
    Kind kind = Kind::WAIT;
    int line = 0;               //  in the text, from 1
    QString who;                //  for a unit: its name, or empty when the tile says which one
    std::optional<Tile> tile;
    Facing facing = Facing::RIGHT;
    int number = 0;
    double seconds = 0;
    QString words;
    QPointF from;               //  in parts of the width and the height
    QPointF to;

    QString text() const;       //  as a line of a script
};

//  The orders under a line "stage ...", or those before the first one: those are for the screen as it is.
struct StageScript{
    QString stage;
    int line = 0;
    std::optional<BattleMap> map;
    std::vector<Order> orders;
};

struct Script{
    std::vector<StageScript> stages;
    QStringList mistakes;       //  "Line 3: ..."
};
//  "field": who stands on the field already (for orders in the middle of a battle).
Script read_script(const QString& text, const QStringList& field = QStringList());

//  Is this the same name, with what the text finder may have read otherwise?
bool same_name(const QString& read, const QString& name);
//  The name as the game writes it. Empty: nobody is called that.
QString operator_name(const QString& written);


}
}
}
#endif
