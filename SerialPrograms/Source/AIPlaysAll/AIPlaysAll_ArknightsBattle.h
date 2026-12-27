/*  AIPlaysAll Arknights: a battle, order after order
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Carries out the orders of AIPlaysAll_ArknightsScript.h. What it goes by:
 *
 *    - The cards of the operators stand at the bottom, against the right edge. The
 *      name of the one that is touched stands at the left of the screen: so it
 *      finds a card by its name, not by its picture. Time goes slowly then.
 *    - A card is dragged to its tile, and a second drag from there says which way
 *      it faces. Without a green tile there the game does not take it.
 *    - A unit on the field that is touched has two buttons beside it: its skill
 *      and the retreat.
 *    - The numbers: enemies down at the top, DP and the unit limit at the right.
 *
 *  Experimental: not tried on a phone yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ArknightsBattle_H
#define PokemonAutomation_AIPlaysAll_ArknightsBattle_H

#include <functional>
#include <map>
#include <optional>
#include <vector>
#include "AIPlaysAll_PhoneGame.h"
#include "AIPlaysAll_ArknightsScript.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace AIPlaysAll{
namespace Arknights{


struct BattleNumbers{
    std::optional<std::pair<int, int>> kills;       //  enemies down, of how many
    std::optional<int> cost;                        //  DP
    std::optional<int> units;                       //  how many can still be deployed
    bool any() const{ return kills || cost || units; }
    //  Only a battle has these.
    bool sure() const{ return units || (kills && cost); }
};

struct BattleRules{
    //  Before a touch that an order asks for outside of a battle: why it is not made. Empty: it may.
    std::function<QString(const PhoneGame::Screen&, const QPoint&)> refuse;
    //  Something happened: the program is not stuck.
    std::function<void()> alive;
    //  An order that the game does not take is given up after this.
    double seconds_an_order = 90;
    //  ... and one that waits for kills or DP after this.
    double seconds_a_wait = 900;
};


class Battle{
public:
    Battle(PhoneGame::Host& host, std::optional<BattleMap> map, BattleRules rules);

    struct Done{
        bool ok = true;
        bool over = false;      //  the battle has its result, or is gone
        QString why;            //  what went wrong
    };
    Done run(const Order& order);
    //  The end of the battle, with the skills that are used each time. False: it did not come.
    bool wait_for_end(double seconds);

    BattleNumbers numbers();
    //  Is there a battle on the screen? Waits at most this long for it. Nothing is touched without one: at the bottom of
    //  another page can be a button.
    bool there_is_one(double seconds = 0);
    bool over() const{ return m_over; }
    //  The names on the cards, from the right. (Touches each of them.)
    QStringList cards();
    //  Works the map out while a card is chosen, when it is not known.
    bool know_map();
    //  The field as it is with a card chosen, with the tiles and their numbers drawn on it. Empty: they are not known.
    QImage tiles_picture();
    const std::optional<BattleMap>& map() const{ return m_map; }
    //  Who was deployed and where.
    const std::map<QString, Tile>& field() const{ return m_field; }

    //  The pause button. False: the game does not stand still (or does not go on).
    bool pause(bool on);
    //  Ends a pause that was made here.
    void go_on();
    //  Closes what is chosen, a card or a unit. (Only in a battle.)
    void let_go();

private:
    struct Bar{
        double width = 0;                           //  of a card
        int seen = 0;                               //  cards up to the last one whose DP was read
        std::map<int, int> costs;                   //  by its place from the right
    };
    //  A part of the screen, in parts of the height from its left edge, its middle or its right edge.
    enum class From{
        LEFT,
        MIDDLE,
        RIGHT,
    };
    struct Part{
        From from;
        double left;
        double top;
        double right;
        double bottom;
    };
    //  Reads only that part: the whole screen takes too long in a battle. (The places are those of the whole.)
    PhoneGame::Screen look_at(const Part& part);
    Bar bar();
    QPoint card_place(const Bar& bar, int index) const;
    QPoint place(From from, double x, double y) const;
    QString chosen();                               //  the name at the left; empty: nothing is chosen
    std::optional<int> choose_card(const QString& who);

    Done deploy(const Order& order);
    Done use_skill(const Order& order, bool wait);
    Done retreat(const Order& order);
    Done speed(int number);
    Done wait_until(const Order& order);
    Done touch_words(const Order& order);
    Done touch(const QPoint& point);
    //  Touches the unit; why it did not work out.
    QString choose_unit(const Order& order, Tile& tile);

    //  Waits, uses the skills that are used each time, and sees whether the battle is over.
    bool over_after(double seconds);
    bool is_over();
    bool says_paused();
    bool is_paused();
    //  Before a look that can come long after the last one: that the battle was not seen since then says nothing.
    void look_again();
    //  Does this one stand there? (Touches the tile.)
    bool stands_there(const QString& who, const Tile& tile, bool high);
    //  An order that leads away from a battle that is over: what comes next is another one.
    void next_screen();
    void alive();

    PhoneGame::Host& m_host;
    const std::optional<BattleMap> m_given;
    std::optional<BattleMap> m_map;
    const BattleRules m_rules;
    QSize m_size;                       //  of the last picture
    std::vector<QString> m_cards;       //  what is known of the cards, from the right (empty: not read)
    std::map<QString, Tile> m_field;
    std::map<QString, bool> m_high;
    std::vector<Order> m_always;
    double m_always_since = 0;
    double m_looked = 0;
    double m_battle_at = 0;             //  when the battle was on the screen last
    double m_read_at = 0;               //  when its numbers were looked for last
    int m_without_numbers = 0;
    bool m_seen = false;                //  the battle was on the screen
    bool m_over = false;
    bool m_paused = false;
};


void add_tests_ArknightsBattle(UnitTestDatabase& database);


}
}
}
#endif
