/*  AIPlaysAll Arknights: the tests of the battles by a script, with a made-up battle
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The made-up battle knows its tiles by the same camera as the program: whether
 *  that is the camera of the game only a real battle can say.
 *
 */

#include <algorithm>
#include <cmath>
#include <set>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_ArknightsAI.h"
#include "AIPlaysAll_ArknightsBattle.h"
#include "AIPlaysAll_ArknightsBattleTools.h"
#include "AIPlaysAll_ArknightsPlay.h"
#include "AIPlaysAll_PhoneGamePretend.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{

using namespace PhoneGame;

namespace{


class PretendBattle : public PretendGame{
public:
    enum class At{ MAP, STAGE, STORY, SQUAD, BATTLE, RESULTS, FAILED, SHOP, WINDOW };

    struct Card{
        QString name;
        int cost = 10;
        bool high = false;
        bool device = false;    //  takes no place in the Unit Limit
    };
    struct Unit{
        QString name;
        Card card;
        Facing facing = Facing::RIGHT;
        double skill_at = 0;
        double skill_until = 0;
        int skills = 0;
        int kills = 0;          //  how many enemies were down when it came
        double since = 0;
    };

    PretendBattle(int width, int height, const BattleMap& on_map)
        : PretendGame(width, height)
        , map(on_map)
        , size(width, height)
    {
        if (map.high.empty()){
            //  The middle row on the ground, one above and one below it high.
            for (int row = 1; row <= map.rows; row++){
                for (int column = 1; column <= map.columns; column++){
                    map.high.push_back(row == map.rows / 2 || row == map.rows / 2 + 2);
                }
            }
        }
    }

    BattleMap map;
    const QSize size;
    At at = At::BATTLE;
    QStringList stages{"1-6", "1-7", "1-8"};
    int first_stage = 0;            //  the leftmost one on the screen
    QString open_stage;
    bool auto_deploy = false;
    bool story = false;
    int sanity = 100;
    int swipes_on_map = 0;

    std::vector<Card> cards;        //  from the right
    std::vector<Card> squad;        //  those of the next battle
    std::map<std::pair<int, int>, Unit> units;
    std::map<QString, Unit> was;    //  everyone who ever stood there
    std::optional<int> card;
    std::optional<std::pair<int, int>> pending;
    std::optional<std::pair<int, int>> unit;
    int limit = 8;
    int total = 30;
    double began = 0;
    double stopped = 0;             //  the time that was spent paused
    double paused_at = 0;
    bool paused = false;
    bool says_paused = true;
    int fast = 1;
    double spent = 0;
    int retreats = 0;
    int battles = 0;
    bool lose = false;
    int bought = 0;
    bool deaf = false;              //  a card falls back
    QPoint dropped;                 //  where the last card was dragged to
    int ends_after_cards = 0;       //  the last enemy falls at this touch of a card (0: not by that)
    int misread = 0;                //  the enemies down are read wrong at this reading of them (0: never)

    bool everywhere = false;        //  not only the rows in the middle
    double time() const{ return (paused ? paused_at : clock) - began - stopped; }
    int kills() const{ return std::clamp((int)((time() - 20) / 6), 0, total); }
    int cost() const{ return std::clamp((int)(10 + time() - spent), 0, 99); }
    double card_width() const{
        return std::min(0.164, size.width() / (double)size.height() / (double)std::max<size_t>(1, cards.size()));
    }

    void start_battle(){
        at = At::BATTLE;
        battles++;
        cards = squad;
        units.clear();
        card.reset();
        unit.reset();
        pending.reset();
        limit = 8;
        began = clock;
        stopped = 0;
        spent = 0;
        paused = false;
    }

    QPoint place(double from, double x, double y) const{
        return QPoint((int)std::lround(from * size.width() + x * size.height()), (int)std::lround(y * size.height()));
    }
    Item words(const QString& text, const QPoint& middle, std::function<void()> does = nullptr) const{
        const int h = std::max(16, size.height() / 24);
        const int w = std::max(h, (int)text.size() * h / 2);
        return Item{text, QRect(middle - QPoint(w / 2, h / 2), QSize(w, h)), std::move(does), QColor(20, 20, 20)};
    }

    virtual std::vector<Item> shows() override{
        std::vector<Item> ret;
        switch (at){
        case At::MAP:
        case At::STAGE:
            for (int c = 0; c < 2 && first_stage + c < stages.size(); c++){
                const QString name = stages[first_stage + c];
                ret.push_back(words(name, place(0.15 + 0.25 * c, 0, 0.5), [this, name]{ at = At::STAGE; open_stage = name; }));
            }
            if (at == At::STAGE){
                ret.push_back(words(open_stage, place(0.8, 0, 0.15)));
                ret.push_back(words(QString("%1/130").arg(sanity), place(0.9, 0, 0.05)));
                ret.push_back(words("Auto Deploy", place(0.88, 0, 0.80), [this]{ auto_deploy = !auto_deploy; }));
                ret.push_back(words("Start", place(0.9, 0, 0.91), [this]{ at = story ? At::STORY : At::SQUAD; }));
                ret.push_back(words("-6", place(0.93, 0, 0.97)));
            }
            break;
        case At::STORY:
            ret.push_back(words("SKIP", place(0.95, 0, 0.05), [this]{ at = At::SQUAD; }));
            ret.push_back(words("Amiya", place(0.2, 0, 0.8)));
            break;
        case At::SQUAD:
            if (auto_deploy){
                ret.push_back(words("The squad cannot be changed", place(0.4, 0, 0.9)));
            }
            for (int c = 0; c < (int)squad.size(); c++){
                ret.push_back(words(squad[(size_t)c].name, place(0.1 + 0.15 * (c % 4), 0, 0.3 + 0.2 * (c / 4))));
            }
            ret.push_back(words("MISSION START", place(0.85, 0, 0.7), [this]{
                sanity -= 6;
                start_battle();
            }));
            break;
        case At::BATTLE:{
            ret.push_back(words(QString("%1/%2").arg(misread == 1 ? 1 : kills()).arg(misread == 1 ? 3 : total), place(0.5, 0, 0.04)));
            ret.push_back(words("3", place(0.5, 0.25, 0.04)));
            ret.push_back(words(QString::number(cost()), place(1, -0.08, 0.70)));
            ret.push_back(words(QString("Unit Limit: %1").arg(limit), place(1, -0.16, 0.775)));
            ret.push_back(words(QString("%1X").arg(fast), place(1, -0.254, 0.0625)));
            for (int c = 0; c < (int)cards.size(); c++){
                ret.push_back(words(QString::number(cards[(size_t)c].cost), place(1, -(c * card_width() + 0.0625), 0.8375)));
            }
            if (card){
                ret.push_back(words(cards[(size_t)*card].name, place(0, 0.17, 0.275)));
            }
            if (unit){
                const Unit& one = units.at(*unit);
                ret.push_back(words(one.name, place(0, 0.17, 0.275)));
                const QPoint button = skill_button(map, Tile{unit->first, unit->second}, size);
                ret.push_back(words(
                    time() < one.skill_until ? QString("STOP") : time() >= one.skill_at ? QString("READY") : QString("%1/20").arg((int)(20 - one.skill_at + time())),
                    button + QPoint(0, size.height() / 20)
                ));
            }
            if (paused && says_paused){
                ret.push_back(words("PAUSE", place(0.5, 0, 0.5)));
            }
            break;
        }
        case At::RESULTS:
            ret.push_back(words("OPERATION COMPLETE", place(0.2, 0, 0.85)));
            break;
        case At::FAILED:
            ret.push_back(words("MISSION FAILED", place(0.25, 0, 0.5)));
            break;
        case At::SHOP:
            ret.push_back(words("Purchase", place(1, -0.08, 0.91), [this]{ bought++; }));
            ret.push_back(words("Originite Prime", place(0.5, 0, 0.4)));
            break;
        case At::WINDOW:
            ret.push_back(words("The record cannot be synchronized", place(0.5, 0, 0.4)));
            break;
        }
        return ret;
    }

    bool takes(const Card& one, const std::pair<int, int>& tile) const{
        const Tile where{tile.first, tile.second};
        return map.has(where) && map.is_high(where).value_or(false) == one.high && !units.contains(tile)
            && one.cost <= cost() && (one.device || limit > 0)
            && (everywhere || (tile.second >= map.rows / 2 && tile.second <= map.rows / 2 + 2));
    }
    virtual QImage picture() override{
        QImage ret = PretendGame::picture();
        if (at == At::BATTLE && kills() >= total){
            at = lose ? At::FAILED : At::RESULTS;
        }
        QPainter painter(&ret);
        if (at == At::BATTLE){
            painter.fillRect(QRect(place(1, -0.3, 0.74), QSize((int)(std::fmod(time(), 1) * size.height() / 4), 6)), Qt::white);
            if (card){
                painter.setPen(Qt::NoPen);
                painter.setBrush(QColor(40, 150, 60));
                for (int column = 1; column <= map.columns; column++){
                    for (int row = 1; row <= map.rows; row++){
                        if (takes(cards[(size_t)*card], {column, row})){
                            painter.drawPolygon(tile_edge(map, Tile{column, row}, cards[(size_t)*card].high, Look::CARD, size));
                        }
                    }
                }
            }
        }
        return ret;
    }
    virtual std::vector<TextLine> read(const QImage& piece) override{
        const QRect part(piece.offset(), piece.size());
        const bool kills_read = part.contains(place(0.5, 0, 0.04));
        std::vector<TextLine> ret;
        for (TextLine& line : PretendGame::read(piece)){
            if (part.contains(line.box.center())){
                line.box.translate(-part.topLeft());
                ret.push_back(std::move(line));
            }
        }
        if (kills_read && misread > 0){
            misread--;
        }
        return ret;
    }

    std::optional<std::pair<int, int>> tile_at(int x, int y, Look look) const{
        std::optional<std::pair<int, int>> ret;
        double least = size.height() * 0.05;
        for (int column = 1; column <= map.columns; column++){
            for (int row = 1; row <= map.rows; row++){
                const Tile tile{column, row};
                const QPoint middle = tile_place(map, tile, map.is_high(tile).value_or(false), look, size);
                const double away = std::hypot(middle.x() - x, middle.y() - y);
                if (away < least){
                    least = away;
                    ret = {column, row};
                }
            }
        }
        return ret;
    }
    bool beside(int x, int y, const QPoint& there) const{
        return std::hypot(there.x() - x, there.y() - y) < size.height() * 0.05;
    }
    std::optional<int> card_at(int x, int y) const{
        const int index = (int)((size.width() - x) / (card_width() * size.height()));
        if (y < size.height() * 0.83 || index < 0 || index >= (int)cards.size()){
            return std::nullopt;
        }
        return index;
    }

    using Host::tap;
    virtual void tap(int x, int y, int msec) override{
        if (at != At::BATTLE){
            PretendGame::tap(x, y, msec);
            return;
        }
        touches << "field";
        if (beside(x, y, place(1, -0.111, 0.074))){
            if (paused){
                stopped += clock - paused_at;
            }else{
                paused_at = clock;
            }
            paused = !paused;
            return;
        }
        if (paused){
            return;
        }
        pending.reset();
        if (unit){
            const std::pair<int, int> there = *unit;
            const Tile tile{there.first, there.second};
            Unit& one = units.at(there);
            if (beside(x, y, skill_button(map, tile, size))){
                if (time() < one.skill_until){
                    one.skills -= 100;      //  (ended before its time)
                }else if (time() >= one.skill_at){
                    one.skills++;
                    one.skill_until = time() + 10;
                    one.skill_at = time() + 30;
                }
                was[one.name] = one;
                return;
            }
            if (beside(x, y, retreat_button(map, tile, size))){
                retreats++;
                limit += one.card.device ? 0 : 1;
                cards.insert(cards.begin(), one.card);
                units.erase(there);
            }
            unit.reset();
            return;
        }
        if (const std::optional<int> index = card_at(x, y)){
            card = index;
            if (ends_after_cards > 0 && --ends_after_cards == 0){
                at = At::RESULTS;
            }
            return;
        }
        if (card){
            card.reset();
            return;
        }
        if (beside(x, y, place(1, -0.254, 0.0625))){
            fast = 3 - fast;
            return;
        }
        const std::optional<std::pair<int, int>> tile = tile_at(x, y, Look::FIELD);
        if (tile && units.contains(*tile)){
            unit = tile;
        }
    }
    virtual void swipe(int x1, int y1, int x2, int y2, int) override{
        if (at == At::MAP){
            swipes_on_map++;
            first_stage = std::clamp(first_stage + (x2 < x1 ? 1 : -1), 0, std::max(0, (int)stages.size() - 2));
            return;
        }
        if (at != At::BATTLE || paused){
            return;
        }
        if (pending && beside(x1, y1, tile_place(map, Tile{pending->first, pending->second}, cards[(size_t)*card].high, Look::CARD, size))){
            const int right = x2 - x1;
            const int down = y2 - y1;
            if (std::hypot(right, down) < size.height() * 0.1){
                pending.reset();
                return;
            }
            Unit one;
            one.card = cards[(size_t)*card];
            one.name = one.card.name;
            one.facing = std::abs(right) > std::abs(down) ? (right > 0 ? Facing::RIGHT : Facing::LEFT) : (down > 0 ? Facing::DOWN : Facing::UP);
            one.skill_at = time() + 20;
            one.kills = kills();
            one.since = time();
            spent += one.card.cost;
            limit -= one.card.device ? 0 : 1;
            units[*pending] = one;
            was[one.name] = one;
            cards.erase(cards.begin() + *card);
            card.reset();
            pending.reset();
            return;
        }
        if (const std::optional<int> index = card_at(x1, y1)){
            card = index;
            dropped = QPoint(x2, y2);
            const std::optional<std::pair<int, int>> tile = tile_at(x2, y2, Look::CARD);
            if (tile && !deaf && takes(cards[(size_t)*index], *tile)){
                pending = tile;
            }
        }
    }
    virtual void went_back() override{
        switch (at){
        case At::STAGE:     at = At::MAP;       break;
        case At::SQUAD:     at = At::STAGE;     break;
        case At::RESULTS:   at = At::STAGE;     break;
        default:            break;
        }
    }
    virtual void touched_nothing() override{
        if (at == At::FAILED || at == At::RESULTS){
            at = At::STAGE;
        }
    }
};


std::vector<PretendBattle::Card> a_squad(){
    return {{"Kroos", 9, true}, {"Myrtle", 8, false}, {"Fang", 9, false}, {"Hibiscus", 14, true}, {"Beagle", 16, false}};
}


class Check{
public:
    void operator()(bool ok, const std::string& what){
        if (!ok){
            m_failures += what + "\n";
        }
    }
    UnitTestResult result() const{
        if (m_failures.empty()){
            return true;
        }
        return m_failures;
    }

private:
    std::string m_failures;
};


class Test_Map : public UnitTest{
public:
    Test_Map()
        : UnitTest("AIPlaysAll::Arknights - where the tiles of a battle are")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Check check;
        check(stages_with_a_map() == 483, "the list of the maps has " + std::to_string(stages_with_a_map()));
        const std::optional<BattleMap> map = map_of_stage(" 1-7 ");
        check(map && map->text() == "map 11x7 camera 2", "the map of 1-7");
        check(!map_of_stage("1-77"), "no map of a stage that is not there");
        if (!map){
            return check.result();
        }
        check(map->is_high(Tile{2, 1}) == true && map->is_high(Tile{4, 3}) == false && !map->is_high(Tile{12, 1}), "high and low tiles of 1-7");

        //  Worked out by hand from how the camera stands.
        const auto is = [&](const QPoint& point, int x, int y, const char* what){
            check(
                std::abs(point.x() - x) <= 1 && std::abs(point.y() - y) <= 1,
                std::string(what) + " is at " + std::to_string(point.x()) + "," + std::to_string(point.y())
            );
        };
        const QSize small(1280, 720);
        const QSize wide(2400, 1080);
        is(tile_place(*map, Tile{4, 3}, false, Look::FIELD, small), 434, 242, "4,3");
        is(tile_place(*map, Tile{4, 3}, false, Look::CARD, small), 544, 271, "4,3 with a card");
        is(tile_place(*map, Tile{4, 3}, false, Look::UNIT, small), 729, 332, "4,3 chosen");
        is(tile_place(*map, Tile{2, 1}, true, Look::FIELD, small), 255, 63, "2,1");
        is(tile_place(*map, Tile{7, 5}, false, Look::FIELD, wide), 1372, 640, "7,5 on a wide phone");
        is(tile_place(*map, Tile{2, 1}, true, Look::CARD, wide), 813, 198, "2,1 with a card on a wide phone");
        is(skill_button(*map, Tile{4, 3}, small), 877, 420, "the skill");
        is(retreat_button(*map, Tile{4, 3}, wide), 1137, 329, "the retreat on a wide phone");

        //  A map that is not in the list, from the green tiles of one card.
        for (const QSize& size : {QSize(1280, 720), QSize(2400, 1080), QSize(1920, 1200)}){
            for (int camera = 1; camera <= CAMERAS; camera++){
                BattleMap other{camera < 4 ? 9 : 12, 8, camera, {}};
                for (int c = 0; c < other.columns * other.rows; c++){
                    other.high.push_back(c * 7 % 5 < 2);
                }
                PretendBattle game(size.width(), size.height(), other);
                game.squad = a_squad();
                game.everywhere = true;
                game.start_battle();
                game.clock += 30;
                std::vector<QImage> pictures;
                for (int card = 0; card < 2; card++){
                    game.card = card;
                    pictures.push_back(game.picture());
                }
                const std::optional<BattleMap> found = find_map(pictures);
                const std::string name = "camera " + std::to_string(camera) + " on " + std::to_string(size.width()) + "x" + std::to_string(size.height());
                check(found.has_value(), name + " was not found");
                if (found){
                    //  (1 is as good as 2: see find_map().)
                    check(found->camera == std::max(2, camera), name + " was taken for " + std::to_string(found->camera));
                }
                game.card.reset();
                check(!find_map({game.picture()}), name + ": a map without green tiles");
            }
        }
        return check.result();
    }
};


class Test_Script : public UnitTest{
public:
    Test_Script()
        : UnitTest("AIPlaysAll::Arknights - reading the script of a battle")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Check check;
        const Script script = read_script(QString::fromUtf8(
            "# A comment\n"
            "\n"
            "stage 1-7   # the first\n"
            "speed 2\n"
            "deploy Myrtle 4,3 right\n"
            "at 6 kills: deploy ch'en the holungday 5,3 UP\r\n"
            "at 20 DP\n"
            "at cost 21: deploy \"Portable Barrier\" 6,3\n"
            "after 3.5 seconds: skill Myrtle\n"
            "always skill 5,3\n"
            "retreat Myrtle\n"
            "wait 2\n"
            "wait for the end\n"
            "stage XX-1\n"
            "map 20x9 camera 3\n"
            "touch \"Start\" 5 seconds\n"
            "touch 50%,80.5%\n"
            "swipe 10%,50% 90%,50%\n"
            "wait for \u201cWave 2\u201d 90 seconds\n"
        ));
        check(script.mistakes.isEmpty(), "mistakes in a good script: " + script.mistakes.join(" | ").toStdString());
        check(script.stages.size() == 2, "two stages");
        if (script.stages.size() == 2){
            QStringList lines;
            for (const StageScript& stage : script.stages){
                lines << stage.stage + (stage.map ? " " + stage.map->text() : QString());
                for (const Order& order : stage.orders){
                    lines << QString::number(order.line) + " " + order.text();
                }
            }
            const QString expected =
                "1-7 map 11x7 camera 2|4 speed 2|5 deploy \"Myrtle\" 4,3 right|6 at 6 kills|6 deploy \"Ch'en the Holungday\" 5,3 up|"
                "7 at 20 DP|8 at 21 DP|8 deploy \"Portable Barrier\" 6,3 right|9 wait 3.5|9 skill \"Myrtle\"|10 always skill 5,3|"
                "11 retreat \"Myrtle\"|12 wait 2|13 wait for the end|XX-1 map 20x9 camera 3|16 touch \"Start\"|17 touch 50%,80.5%|"
                "18 swipe 10%,50% 90%,50%|19 wait for \"Wave 2\"";
            check(lines.join("|") == expected, "read as: " + lines.join("|").toStdString());
            check(script.stages[1].orders[0].seconds == 5 && script.stages[1].orders[3].seconds == 90, "the seconds of a wait");
        }

        //  Each of these is said, with its line.
        const std::vector<std::pair<const char*, const char*>> WRONG{
            {"deploy Exusiay 4,3 right", ""},                   //  (one letter: that is Exusiai)
            {"deploy Nobody 4,3 right", "no operator is called"},
            {"deploy Myrtle 4 3 right", "no operator is called"},
            {"deploy Myrtle 4,3 east", "does not belong here"},
            {"stage 1-7\ndeploy Myrtle 12,3 right", "has no tile 12,3"},
            {"skill Myrtle", "not on the field yet"},
            {"deploy Myrtle 4,3 up\nretreat Myrtle\nskill Myrtle", "not on the field yet"},
            {"speed 3", "from 1 to 2"},
            {"jump", "is no order"},
            {"touch \"Start", "not closed"},
            {"touch 50%,180%", "is no place"},
            {"touch 4,3", "is no place"},
            {"map 11x7 camera 2\nstage 1-7\ndeploy Myrtle 4,3 right", "belong to no stage"},
            {"wait for words", "stand in quotes"},
            {"wait forever", "no number of seconds"},
            {"at 6 enemies: skill Myrtle", "kills, DP or seconds"},
            {"map 11x7", "camera and its number are missing"},
            {"map 11x7 camera 9", "from 1 to 7"},
            {"stage 1-7", "there are no orders for stage 1-7"},
        };
        for (const auto& [text, expected] : WRONG){
            const QString said = read_script(text).mistakes.join(" | ");
            check(
                *expected == 0 ? said.isEmpty() : said.startsWith("Line ") && said.contains(expected),
                std::string("\"") + text + "\" gives \"" + said.toStdString() + "\""
            );
        }
        check(read_script("skill Myrtle", {"Myrtle"}).mistakes.isEmpty(), "who stands there already");
        check(same_name("Myrt1e", "Myrtle") && !same_name("Kroos", "Myrtle") && !same_name("", "Myrtle"), "names that are read");
        check(!same_name("Ch'en the Holungday", "Ch'en"), "Ch'en is not Ch'en the Holungday");
        return check.result();
    }
};


class Test_Battle : public UnitTest{
public:
    Test_Battle()
        : UnitTest("AIPlaysAll::Arknights - a battle by a script on a made-up phone")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Check check;
        for (const QSize& size : {QSize(1280, 720), QSize(2400, 1080), QSize(1920, 1200)}){
            whole_stage(check, size);
        }
        unknown_map(check);
        what_goes_wrong(check);
        more_places(check);
        no_battle(check);
        pauses(check);
        return check.result();
    }

private:
    static ArknightsPlayer player_of(PretendBattle& game, int& won, int& lost){
        PlayOptions options;
        options.happened = [&](Event event){
            won += event == Event::BATTLE_WON;
            lost += event == Event::BATTLE_LOST;
        };
        return ArknightsPlayer(game, std::move(options));
    }

    //  From the map with another stage open, with Auto Deploy on and a story before the battle.
    static void whole_stage(Check& check, const QSize& size){
        const std::string name = std::to_string(size.width()) + "x" + std::to_string(size.height()) + ": ";
        BattleMap map{11, 7, 2, {}};
        PretendBattle game(size.width(), size.height(), map);
        game.stages = QStringList{"1-4", "1-5", "1-6", "1-7", "1-11"};
        game.first_stage = 3;
        game.open_stage = "1-11";
        game.at = PretendBattle::At::STAGE;
        game.auto_deploy = true;
        game.story = true;
        game.squad = a_squad();
        game.sanity = 17;
        Script script = read_script(
            "stage 1-5\n"
            "map 11x7 camera 2\n"
            "speed 2\n"
            "deploy Fang 5,4 left\n"
            "deploy Kroos 6,5 up\n"
            "always skill Kroos\n"
            "at 5 kills: deploy Beagle 7,4 down\n"
            "skill Fang\n"
            "at 12 kills: retreat Fang\n"
            "deploy Fang 5,4 right"
        );
        check(script.mistakes.isEmpty(), name + script.mistakes.join(" | ").toStdString());
        int won = 0;
        int lost = 0;
        ArknightsPlayer player = player_of(game, won, lost);
        FightOptions options;
        options.times = 5;
        FightResult result;
        try{
            player.open_stage("1-5");
            check(game.open_stage == "1-5" && game.at == PretendBattle::At::STAGE, name + "the stage was opened");
            result = player.fight(script.stages[0], options);
        }catch (const GameStopped& stopped){
            check(false, name + "stopped: " + stopped.why.toStdString());
        }
        const std::string log = "\n" + game.notes.join("\n").toStdString();
        //  (17 Sanity is two battles of 6.)
        check(result.won == 2 && won == 2 && lost == 0 && game.battles == 2, name + "two battles were won, then the Sanity was used up" + log);
        check(result.missed == 0, name + "every order worked out" + log);
        check(game.fast == 2, name + "the speed");
        check(game.retreats == 2, name + "one retreat a battle");
        const auto stood = [&](const char* who, int column, int row, Facing facing){
            const auto iter = game.units.find({column, row});
            check(iter != game.units.end() && iter->second.name == who && iter->second.facing == facing, name + who + " stands where it should" + log);
        };
        stood("Kroos", 6, 5, Facing::UP);
        stood("Beagle", 7, 4, Facing::DOWN);
        stood("Fang", 5, 4, Facing::RIGHT);
        check(game.was["Beagle"].kills >= 5 && game.was["Fang"].kills >= 12, name + "it waited for the kills");
        check(game.was["Kroos"].skills >= 3, name + "a skill that is used each time: " + std::to_string(game.was["Kroos"].skills));
        check(!game.auto_deploy, name + "Auto Deploy is off");
    }

    static void unknown_map(Check& check){
        //  The numbers are those of the map that the program works out itself, which is larger.
        const BattleMap real{9, 8, 5, {}};
        PretendBattle game(1280, 720, real);
        game.squad = a_squad();
        game.start_battle();
        Battle battle(game, std::nullopt, BattleRules());
        check(battle.there_is_one(), "the battle is seen");
        check(battle.know_map() && battle.map()->camera == 5, "the map is worked out");
        check(!battle.tiles_picture().isNull(), "a picture with the tiles");
        if (!battle.map()){
            return;
        }
        //  Where the made-up battle has 5,5 (on the ground), the program has another number.
        const QPoint there = tile_place(real, Tile{5, 5}, false, Look::CARD, game.size);
        Order order;
        order.kind = Order::Kind::DEPLOY;
        order.who = "Fang";
        order.facing = Facing::UP;
        for (int column = 1; column <= battle.map()->columns; column++){
            for (int row = 1; row <= battle.map()->rows; row++){
                if (tile_place(*battle.map(), Tile{column, row}, false, Look::CARD, game.size) == there){
                    order.tile = Tile{column, row};
                }
            }
        }
        if (!order.tile){
            check(false, "none of its tiles is that one");
            return;
        }
        check(battle.run(order).ok && game.units.contains({5, 5}), "deployed on a map that was worked out");
        check(battle.cards() == QStringList({"Kroos", "Myrtle", "Hibiscus", "Beagle"}), "the cards: " + battle.cards().join(", ").toStdString());

        //  A map that was worked out does not say which tiles are high: the green on them does.
        Order high = order;
        high.who = "Kroos";
        high.tile->row -= 1;
        check(battle.run(high).ok && game.units.contains({5, 4}), "deployed on a high tile of that map");
        const QPoint away = game.dropped - tile_place(real, Tile{5, 4}, true, Look::CARD, game.size);
        check(away.manhattanLength() <= 4, "in the middle of that high tile");

        //  At the start no card has its DP yet, so no tile is green.
        BattleMap uneven = real;
        for (int c = 0; c < real.columns * real.rows; c++){
            uneven.high.push_back(c * 7 % 5 > 2);
        }
        PretendBattle poor(1280, 720, uneven);
        poor.squad = {{"Myrtle", 30, false}, {"Fang", 31, false}, {"Beagle", 32, false}};
        poor.total = 1000;
        poor.everywhere = true;
        poor.start_battle();
        Battle later(poor, std::nullopt, BattleRules());
        Order first = order;
        first.who = "Myrtle";
        const Battle::Done waited = later.run(first);
        check(waited.ok && poor.units.contains({5, 5}), "the map is worked out once there is a card with enough DP: " + waited.why.toStdString());

        //  More cards than fit.
        for (const char* more : {"Melantha", "Ansel", "Steward", "Popukar", "Midnight", "Orchid", "Cardigan", "Plume", "Vanilla"}){
            game.cards.push_back({more, 12, false});
        }
        order.who = "Vanilla";
        order.tile->column += 1;
        const Battle::Done done = battle.run(order);
        check(done.ok && game.units.contains({6, 5}), "the last one of thirteen cards: " + done.why.toStdString());
    }

    static void what_goes_wrong(Check& check){
        const auto one = [&](const char* text, const char* why, const std::function<void(PretendBattle&)>& change){
            PretendBattle game(1280, 720, BattleMap{11, 7, 2, {}});
            game.squad = a_squad();
            game.total = 1000;
            game.start_battle();
            change(game);
            BattleRules rules;
            rules.seconds_a_wait = 30;
            rules.seconds_an_order = 40;
            Battle battle(game, game.map, std::move(rules));
            const Script script = read_script(text);
            check(script.mistakes.isEmpty(), std::string(text) + ": " + script.mistakes.join(" | ").toStdString());
            QString said;
            for (const Order& order : script.stages[0].orders){
                const Battle::Done done = battle.run(order);
                said = done.ok ? QString() : done.why;
            }
            check(*why == 0 ? said.isEmpty() : said.contains(why), std::string(text) + " says: " + said.toStdString());
            return std::pair(game.units.size(), game.was);
        };
        const auto nothing = [](PretendBattle&){};
        check(one("deploy Fang 5,3 up", "does not turn green", nothing).first == 0, "nobody on a tile that is not for them");
        check(one("deploy Myrtle 5,4 up\ndeploy Fang 5,4 up", "does not turn green", nothing).first == 1, "nobody on top of another");
        check(one("deploy Exusiai 5,3 up", "its card is not there", nothing).first == 0, "nobody who is not in the squad");
        check(one("deploy Fang 5,4 up", "unit limit", [](PretendBattle& game){ game.limit = 0; }).first == 0, "nobody past the limit");
        check(one("deploy Fang 5,4 up", "enough DP", [](PretendBattle& game){ game.cards[2].cost = 99; }).first == 0, "nobody without the DP");
        check(one("deploy Fang 5,4 up", "does not show it on the field", [](PretendBattle& game){ game.deaf = true; }).first == 0, "a card that falls back is told");
        one("at 500 kills", "did not come to 500 kills", nothing);
        one("deploy Fang 5,4 up\nskill 6,4", "nobody stands on tile 6,4", nothing);
        //  One skill, and it is not ended by a second order while it works.
        const auto [count, was] = one("deploy Fang 5,4 up\nskill Fang\nskill Fang", "", nothing);
        check(count == 1 && was.at("Fang").skills == 1, "a skill that works is left alone");
        //  Somebody else stands there: the one who was deployed is gone, and a hand put another one on the tile.
        {
            PretendBattle game(1280, 720, BattleMap{11, 7, 2, {}});
            game.squad = a_squad();
            game.total = 1000;
            game.start_battle();
            Battle battle(game, game.map, BattleRules());
            const Script script = read_script("deploy Fang 5,4 up\nskill Fang\nretreat Fang");
            check(battle.run(script.stages[0].orders[0]).ok, "Fang is deployed");
            game.units.at({5, 4}).name = "Beagle";
            for (int order = 1; order < 3; order++){
                const Battle::Done done = battle.run(script.stages[0].orders[order]);
                check(!done.ok && done.why.contains("Beagle stands there"), "another one is left alone: " + done.why.toStdString());
            }
            check(game.units.size() == 1 && game.units.at({5, 4}).skills == 0, "nothing was done with another one");
        }
        //  The end comes while the script still waits.
        PretendBattle game(1280, 720, BattleMap{11, 7, 2, {}});
        game.squad = a_squad();
        game.total = 3;
        game.start_battle();
        Battle battle(game, game.map, BattleRules());
        Script script = read_script("at 10 kills: deploy Fang 5,4 up");
        const Battle::Done done = battle.run(script.stages[0].orders[0]);
        check(!done.ok && done.over && battle.over(), "a battle that is over before the order");
        const int before = (int)game.touches.size();
        check(battle.run(script.stages[0].orders[1]).over && (int)game.touches.size() == before, "nothing is touched after it");
        ends_in_between(check);

        //  A lost one.
        PretendBattle lose(1280, 720, BattleMap{11, 7, 2, {}});
        lose.at = PretendBattle::At::STAGE;
        lose.open_stage = "1-6";
        lose.squad = a_squad();
        lose.lose = true;
        int won = 0;
        int lost = 0;
        ArknightsPlayer player = player_of(lose, won, lost);
        FightOptions options;
        options.times = 3;
        options.most_lost = 2;
        try{
            const FightResult result = player.fight(read_script("deploy Fang 5,4 up").stages[0], options);
            check(result.won == 0 && result.lost == 2 && lost == 2 && lose.battles == 2, "two lost battles and no more");
        }catch (const GameStopped& stopped){
            check(false, "a lost battle stopped it: " + stopped.why.toStdString());
        }
    }

    //  The battle can end between two touches, and what comes then is another page.
    static void ends_in_between(Check& check){
        const auto start = [](PretendBattle& game){
            game.squad = a_squad();
            game.total = 1000;
            game.start_battle();
            game.clock += 60;
        };
        const Script script = read_script("deploy Beagle 5,4 up\nalways skill Beagle\nwait for the end");
        for (int cards = 1; cards <= 4; cards++){
            PretendBattle game(1280, 720, BattleMap{11, 7, 2, {}});
            start(game);
            game.ends_after_cards = cards;
            Battle battle(game, game.map, BattleRules());
            const Battle::Done done = battle.run(script.stages[0].orders[0]);
            check(
                !done.ok && done.over && game.at == PretendBattle::At::RESULTS && game.touches.size() == cards,
                "the battle ends at card " + std::to_string(cards) + ": " + done.why.toStdString() + "; " + std::to_string(game.touches.size()) + " touches"
            );
        }
        //  A window of the game lies over it: whoever runs the script has to answer that, and soon.
        {
            PretendBattle game(1280, 720, BattleMap{11, 7, 2, {}});
            start(game);
            Battle battle(game, game.map, BattleRules());
            check(battle.run(script.stages[0].orders[0]).ok && battle.run(script.stages[0].orders[1]).ok, "Beagle is deployed");
            game.at = PretendBattle::At::WINDOW;
            const double from = game.clock;
            const int before = (int)game.touches.size();
            check(battle.run(script.stages[0].orders[2]).ok && battle.over(), "a battle behind a window is over");
            check(game.clock - from < 120 && (int)game.touches.size() == before, "it took " + std::to_string(game.clock - from) + " seconds");
        }
        //  Left by hand while the program had paused it: another page stands still too.
        {
            PretendBattle game(1280, 720, BattleMap{11, 7, 2, {}});
            start(game);
            Battle battle(game, game.map, BattleRules());
            check(battle.pause(true), "paused, to leave it");
            game.at = PretendBattle::At::STAGE;
            const int before = (int)game.touches.size();
            battle.go_on();
            check(!battle.pause(true) && !battle.pause(false) && (int)game.touches.size() == before, "nothing is touched on the page after a pause");
        }
    }

    //  Tiles behind the operator at the left, devices, and a battle that is paused when the script starts.
    static void more_places(Check& check){
        PretendBattle game(1280, 720, BattleMap{11, 7, 2, {}});
        game.squad = a_squad();
        game.squad.push_back({"Roadblock", 5, false, true});
        game.squad.push_back({"Vulcan", 90, false});
        game.total = 1000;
        game.start_battle();
        game.clock += 30;
        BattleRules rules;
        rules.seconds_an_order = 40;
        Battle battle(game, game.map, std::move(rules));
        const Script script = read_script(
            "deploy Fang 2,4 right\ndeploy \"Roadblock\" 6,4\nretreat \"Roadblock\"\ndeploy \"Roadblock\" 7,4\ndeploy Vulcan 1,4 up"
        );
        check(script.mistakes.isEmpty(), script.mistakes.join(" | ").toStdString());
        const std::vector<Order>& orders = script.stages[0].orders;
        const double from = game.clock;
        Battle::Done done = battle.run(orders[0]);
        check(done.ok && game.units.contains({2, 4}), "a tile behind the operator at the left: " + done.why.toStdString());
        game.limit = 0;
        for (int order = 1; order <= 3; order++){
            done = battle.run(orders[(size_t)order]);
            check(done.ok, orders[(size_t)order].text().toStdString() + ": " + done.why.toStdString());
        }
        check(game.units.contains({7, 4}) && !game.units.contains({6, 4}) && game.limit == 0, "a device takes no place");
        check(game.clock - from < 60, "four orders took " + std::to_string(game.clock - from) + " seconds");
        game.limit = 3;
        game.spent += 60;
        done = battle.run(orders[4]);
        check(!done.ok && done.why.contains("enough DP"), "behind the operator only the DP says no: " + done.why.toStdString());

        //  Paused by the player before the start.
        PretendBattle still(1280, 720, BattleMap{11, 7, 2, {}});
        still.squad = a_squad();
        still.total = 10;
        still.start_battle();
        still.paused_at = still.clock;
        still.paused = true;
        int won = 0;
        int lost = 0;
        ArknightsPlayer player = player_of(still, won, lost);
        const int missed = player.run_script(read_script("map 11x7 camera 2\ndeploy Fang 5,4 up").stages[0], FightOptions());
        check(missed == 0 && still.was.contains("Fang"), "a battle that was paused goes on\n" + still.notes.join("\n").toStdString());
    }

    //  On another page than a battle nothing is touched but what a script asks for, and never what costs money.
    static void no_battle(Check& check){
        PretendBattle game(1280, 720, BattleMap{11, 7, 2, {}});
        game.at = PretendBattle::At::SHOP;
        BattleRules rules;
        rules.refuse = [](const Screen& screen, const QPoint& point){
            return QString::fromStdString(Android::phone_touch_refusal(screen, point, *ai_preset().limits, Android::PhoneRules::none()));
        };
        Battle battle(game, game.map, std::move(rules));
        const Script script = read_script(
            "deploy Fang 5,4 up\nskill Fang\nalways skill Fang\nretreat Fang\nspeed 2\nwait for the end\n"
            "touch \"Purchase\"\ntouch 95%,91%"
        );
        for (const Order& order : script.stages[0].orders){
            check(!battle.run(order).ok, "without a battle: " + order.text().toStdString());
        }
        Battle unknown(game, std::nullopt, BattleRules());
        check(unknown.cards().isEmpty() && !unknown.know_map() && unknown.tiles_picture().isNull() && !unknown.pause(true), "without a battle: a look at it");
        check(game.touches.isEmpty() && game.bought == 0, "touched without a battle: " + game.touches.join(", ").toStdString());
    }

    static void pauses(Check& check){
        for (const bool says : {true, false}){
            PretendBattle game(1280, 720, BattleMap{11, 7, 2, {}});
            game.squad = a_squad();
            game.says_paused = says;
            game.start_battle();
            Battle battle(game, game.map, BattleRules());
            check(battle.pause(true) && game.paused, "paused");
            check(battle.pause(true) && game.paused, "still paused");
            battle.go_on();
            check(!game.paused, "it goes on");
            check(battle.pause(false) && !game.paused, "and stays so");
        }
    }
};


class Test_BattleTools : public UnitTest{
public:
    Test_BattleTools()
        : UnitTest("AIPlaysAll::Arknights - AI Plays: the orders of a battle in one call")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Check check;
        PretendBattle game(1600, 720, BattleMap{11, 7, 2, {}});
        game.squad = a_squad();
        game.total = 60;
        game.start_battle();
        check(ai_preset().make_tools != nullptr, "AI Plays has the tools");
        const std::unique_ptr<Android::PhoneTools> tools = make_battle_tools(game, *ai_preset().limits);
        const auto call = [&](const char* name, const char* input){
            ClaudePlays::PlayCall ret;
            ret.name = name;
            ret.input = input;
            return tools->run(ret).value_or(ClaudePlays::PlayResult{"no tool", true, ""});
        };
        const auto has = [&](const ClaudePlays::PlayResult& result, const char* words, const char* what){
            check(result.text.find(words) != std::string::npos, std::string(what) + ": " + result.text);
        };
        check(!tools->run(ClaudePlays::PlayCall()), "another tool is not one of these");
        check(tools->tools().size() == 2 && !tools->instructions().empty(), "two tools");

        ClaudePlays::PlayResult result = call("battle_look", "{\"stage\":\"1-7\"}");
        check(!result.is_error && !result.image.empty() && game.paused, "a look has a picture, and pauses: " + result.text);
        has(result, "Kroos, Myrtle, Fang, Hibiscus, Beagle", "the cards");
        has(result, "map 11x7 camera 2", "the map");
        const int down = game.kills();
        game.clock += 300;
        check(game.kills() == down, "time stands still while the AI thinks");

        result = call("battle_orders", "{\"orders\":\"deploy Fang 5,4 right\\ndeploy Kroos 6,3 up\\nat 4 kills: skill Fang\"}");
        check(!result.is_error && game.units.size() == 2 && game.was["Fang"].skills == 1 && game.paused, "three orders: " + result.text);
        has(result, "Fang on 5,4", "who stands where");
        for (int reading = 1; reading <= 6; reading++){
            game.misread = reading;
            result = call("battle_orders", "{\"orders\":\"after 0.1 seconds\"}");
            check(!result.is_error, "a number that is read wrong once is no other battle: " + result.text);
            has(result, "Kroos on 6,3", "still who stands where");
        }
        game.misread = 0;
        result = call("battle_orders", "{\"orders\":\"skill Kroos\\nskill Beagle\"}");
        check(result.is_error && game.was["Kroos"].skills == 0, "nothing is done when a line is wrong: " + result.text);
        result = call("battle_orders", "{\"orders\":\"stage 1-7\\nskill Kroos\"}");
        check(result.is_error, "no stage in the orders");
        result = call("battle_orders", "{\"orders\":\"deploy Hibiscus 5,4 up\"}");
        check(result.is_error && game.units.size() == 2 && game.paused, "an order that does not work out: " + result.text);
        has(result, "does not turn green", "and why");
        result = call("battle_orders", "{\"orders\":\"wait for the end\"}");
        check(!result.is_error, "the end: " + result.text);
        has(result, "battle is over", "the end is told");
        const int before = (int)game.touches.size();
        result = call("battle_look", "{}");
        check(result.is_error && (int)game.touches.size() == before, "no battle on the screen: " + result.text);

        //  The next battle starts from nothing.
        game.start_battle();
        result = call("battle_look", "{\"stage\":\"1-7\"}");
        check(!result.is_error, "a new battle: " + result.text);
        has(result, "nobody", "nobody stands there yet");
        //  Another battle has begun since the last call, and its end was never seen.
        result = call("battle_orders", "{\"orders\":\"deploy Fang 5,4 right\"}");
        has(result, "Fang on 5,4", "who stands in the new one");
        game.total = 44;
        game.start_battle();
        result = call("battle_orders", "{\"orders\":\"deploy Fang 5,4 right\"}");
        check(result.is_error && game.units.empty() && game.paused, "no orders for a battle it has not looked at: " + result.text);
        has(result, "another battle", "and it says so");
        game.start_battle();
        game.total = 45;
        result = call("battle_look", "{\"stage\":\"1-7\"}");
        check(!result.is_error, "one more battle: " + result.text);
        has(result, "Deployed by these tools: nobody", "nobody stands in that one");
        return check.result();
    }
};


}   //  namespace


void add_tests_ArknightsBattle(UnitTestDatabase& database){
    database.add<Test_Map>();
    database.add<Test_Script>();
    database.add<Test_Battle>();
    database.add<Test_BattleTools>();
}


}
}
}
