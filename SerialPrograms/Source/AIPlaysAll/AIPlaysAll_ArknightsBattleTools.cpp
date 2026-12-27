/*  AIPlaysAll Arknights: a battle for AI Plays
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <QJsonDocument>
#include <QJsonObject>
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "ClaudePlays/ClaudePlays_Consoles.h"
#include "AIPlaysAll_ArknightsBattle.h"
#include "AIPlaysAll_ArknightsBattleTools.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{

using namespace PhoneGame;
using ClaudePlays::PlayCall;
using ClaudePlays::PlayResult;
using ClaudePlays::PlayTool;


namespace{


//  A call comes back within this many seconds, about: the AI sees what happened, and the player can stop it.
constexpr double LONGEST_CALL = 240;
constexpr int MOST_ORDERS = 12;


class BattleTools : public Android::PhoneTools{
public:
    BattleTools(Host& phone, const Android::PhoneLimits& limits)
        : m_phone(phone)
        , m_limits(limits)
    {}

    virtual std::vector<PlayTool> tools() const override{
        PlayTool look;
        look.name = "battle_look";
        look.description =
            "Only in a battle of Arknights. Says how the battle stands (enemies down, DP, Unit Limit, the cards in the bar with "
            "their price, who stands where), sends a picture of the field with the number of each tile on it (column,row), and "
            "pauses the game. The view of that picture is tilted: never use its places for touch.";
        look.input_schema =
            "{\"type\":\"object\",\"properties\":{"
            "\"stage\":{\"type\":\"string\",\"description\":\"the name of the stage, such as 1-7, if you know it: its map may be known\"}"
            "}}";
        PlayTool orders;
        orders.name = "battle_orders";
        orders.description =
            "Only in a battle of Arknights. Lets the game go on, carries out these orders one after the other, says what came of "
            "each and pauses the game again. One order a line, at most 12:\n"
            "deploy NAME COLUMN,ROW up|down|left|right (waits until there is enough DP)\n"
            "skill NAME (waits until it is ready)\n"
            "always skill NAME (from now on each time it is ready, while orders are carried out)\n"
            "retreat NAME\n"
            "at 6 kills: ORDER (or: at 20 DP: ORDER, after 5 seconds: ORDER; without an order it only waits)\n"
            "speed 1|2\n"
            "wait for the end (at most four minutes; then call it again)\n"
            "A name as the game writes it; that of a device in quotes. For someone on the field the tile will do in place of the name.";
        orders.input_schema =
            "{\"type\":\"object\",\"properties\":{"
            "\"orders\":{\"type\":\"string\",\"description\":\"the lines\"}"
            "},\"required\":[\"orders\"]}";
        return {std::move(look), std::move(orders)};
    }

    virtual std::string instructions() const override{
        return
            "In a battle use battle_look and battle_orders in place of touch and swipe: they deploy in one call, know where the "
            "tiles are, and pause the game while you think. First battle_look, then a plan, then a few orders at a time, and "
            "\"wait for the end\" once the routes hold. When an order does not work out twice in a row, look at the "
            "screen and do it with touch and swipe.";
    }

    virtual std::optional<PlayResult> run(const PlayCall& call) override{
        if (call.name != "battle_look" && call.name != "battle_orders"){
            return std::nullopt;
        }
        const QJsonObject input = QJsonDocument::fromJson(QByteArray::fromStdString(call.input)).object();
        return call.name == "battle_look" ? look(input.value("stage").toString()) : orders(input.value("orders").toString());
    }

private:
    static PlayResult error(const QString& text){
        PlayResult ret;
        ret.is_error = true;
        ret.text = text.toStdString();
        return ret;
    }

    void new_battle(std::optional<BattleMap> map){
        BattleRules rules;
        rules.refuse = [this](const Screen& screen, const QPoint& point){
            return QString::fromStdString(Android::phone_touch_refusal(screen, point, m_limits, Android::PhoneRules::all(false)));
        };
        rules.seconds_an_order = 60;
        rules.seconds_a_wait = LONGEST_CALL;
        m_battle = std::make_unique<Battle>(m_phone, std::move(map), std::move(rules));
        m_kills.reset();
    }

    //  The number of enemies down, when two readings agree: with one that was read wrong, this would seem another battle.
    std::optional<std::pair<int, int>> kills(){
        std::optional<std::pair<int, int>> before;
        for (int turn = 0; turn < 4; turn++){
            const std::optional<std::pair<int, int>> now = m_battle->numbers().kills;
            if (now && now == before){
                return now;
            }
            before = now;
            m_phone.wait(200);
        }
        return std::nullopt;
    }

    //  The battle on the screen; not the last one, when that is over. False: there is none.
    bool find_battle(bool& another){
        another = false;
        if (!m_battle || m_battle->over()){
            new_battle(std::nullopt);
        }else{
            //  (The numbers can be dark on a paused screen.)
            m_battle->go_on();
        }
        if (!m_battle->there_is_one(6)){
            return false;
        }
        const std::optional<std::pair<int, int>> now = kills();
        another = m_kills && now && (now->second != m_kills->second || now->first < m_kills->first);
        if (another){
            new_battle(std::nullopt);
        }
        if (now){
            m_kills = now;
        }
        return true;
    }

    QString state(){
        const std::optional<std::pair<int, int>> down = kills();
        if (down){
            m_kills = down;
        }
        const BattleNumbers numbers = m_battle->numbers();
        QStringList ret;
        ret << "Enemies down: " + (down ? QString("%1 of %2").arg(down->first).arg(down->second) : QString("not read"))
            + ". DP: " + (numbers.cost ? QString::number(*numbers.cost) : QString("not read"))
            + ". More that may stand: " + (numbers.units ? QString::number(*numbers.units) : QString("not read")) + ".";
        QStringList field;
        for (const auto& [who, tile] : m_battle->field()){
            field << who + " on " + tile_name(tile);
        }
        ret << "Deployed by these tools: " + (field.isEmpty() ? QString("nobody") : field.join("; ")) + ".";
        return ret.join("\n");
    }
    QString pause(){
        return m_battle->pause(true) ? "The game is paused." : "The game could not be paused: time goes on.";
    }

    PlayResult look(const QString& stage){
        bool another = false;
        if (!find_battle(another)){
            return error("There is no battle on the screen (no Unit Limit and DP at the right). Use look.");
        }
        if (!m_battle->map() && !stage.isEmpty()){
            if (std::optional<BattleMap> map = map_of_stage(stage)){
                new_battle(std::move(map));
            }
        }
        m_battle->pause(false);
        PlayResult ret;
        QStringList text;
        const QStringList cards = m_battle->cards();
        const QImage tiles = m_battle->tiles_picture();
        text << state();
        text << "Cards, from the right: " + (cards.isEmpty() ? QString("none were read") : cards.join(", ")) + ".";
        if (tiles.isNull()){
            text << "The tiles could not be worked out yet: that needs a card that can be deployed now. Try again when there is more DP.";
        }else{
            text << m_battle->map()->text() + ". The picture has the number of each tile (column,row).";
            int width = 0;
            int height = 0;
            ClaudePlays::fit_picture(tiles.width(), tiles.height(), 648, 1152, width, height);
            const ImageRGB32 frame = QImage_to_ImageRGB32(tiles.convertToFormat(QImage::Format_ARGB32));
            ret.image = Assistant::play_picture(frame, width, height, 1, Assistant::PlayPictureFormat::JPEG);
        }
        text << pause();
        ret.text = text.join("\n").toStdString();
        return ret;
    }

    PlayResult orders(const QString& lines){
        bool another = false;
        if (!find_battle(another)){
            return error("There is no battle on the screen (no Unit Limit and DP at the right). Use look.");
        }
        if (another){
            //  (The numbers of the tiles can be others now.)
            return error("Nothing was done: this is another battle than before. Call battle_look first.\n" + pause());
        }
        QStringList field;
        for (const auto& [who, tile] : m_battle->field()){
            field << who;
        }
        Script script = read_script(lines, field);
        if (script.stages.size() > 1 || (script.stages.size() == 1 && !script.stages[0].stage.isEmpty())){
            script.mistakes << "A line \"stage\" does not belong here: say it to battle_look.";
        }
        if (script.stages.empty() || script.stages[0].orders.empty()){
            script.mistakes << "There are no orders.";
        }else if ((int)script.stages[0].orders.size() > 2 * MOST_ORDERS){
            script.mistakes << QString("These are more than %1 orders.").arg(MOST_ORDERS);
        }
        if (!script.mistakes.isEmpty()){
            return error("Nothing was done:\n" + script.mistakes.join("\n"));
        }
        if (!m_battle->map() && script.stages[0].map){
            new_battle(script.stages[0].map);
        }

        m_battle->pause(false);
        QStringList text;
        const double end = m_phone.now() + LONGEST_CALL;
        bool failed = false;
        for (Order order : script.stages[0].orders){
            const QString line = QString("Line %1 (%2): ").arg(order.line).arg(order.text());
            if (m_phone.now() > end){
                text << line + "not begun, this took too long already. Give it again.";
                continue;
            }
            order.seconds = std::min(order.seconds, std::max(1., end - m_phone.now()));
            const Battle::Done done = m_battle->run(order);
            if (!done.ok && !done.over && order.kind == Order::Kind::END){
                text << line + "it still goes on. Look, and call this again.";
                break;
            }
            failed = failed || !done.ok;
            text << line + (done.ok ? QString("done.") : done.why + ".");
            if (m_battle->over()){
                break;
            }
        }
        //  (It can have ended during the last order.)
        if (!m_battle->over()){
            m_battle->there_is_one(2);
        }
        if (m_battle->over()){
            text << "The battle is over. Look at its result.";
        }else{
            text << state();
            text << pause();
        }
        PlayResult ret;
        ret.text = text.join("\n").toStdString();
        ret.is_error = failed;
        return ret;
    }

    Host& m_phone;
    const Android::PhoneLimits m_limits;
    std::unique_ptr<Battle> m_battle;
    std::optional<std::pair<int, int>> m_kills;
};


}   //  namespace


std::unique_ptr<Android::PhoneTools> make_battle_tools(Host& phone, const Android::PhoneLimits& limits){
    return std::make_unique<BattleTools>(phone, limits);
}


}
}
}
