/*  AIPlaysAll Arknights: a battle, order after order
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <QRegularExpression>
#include "AIPlaysAll_ArknightsPlay.h"
#include "AIPlaysAll_ArknightsBattle.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{

using namespace PhoneGame;


namespace{


//  A card, in parts of the height; with more cards than fit they are narrower.
constexpr double CARD_WIDTH = 0.164;
constexpr double CARD_MIDDLE = 0.91;
//  The DP on a card, from its right edge.
constexpr double CARD_COST = 0.0625;
constexpr int MOST_CARDS = 16;

//  Green enough to stand on.
constexpr double LIT = 0.4;

//  A battle that was not seen for so long is gone: another page or a window of the game is there.
constexpr double GONE_AFTER = 60;

std::optional<int> only_number(const QString& text){
    //  (The sign of the DP before it can be read as a letter.)
    static const QRegularExpression NUMBER("^[^0-9]{0,2}([0-9]{1,3})$");
    const QRegularExpressionMatch m = NUMBER.match(text.trimmed());
    if (!m.hasMatch()){
        return std::nullopt;
    }
    return m.captured(1).toInt();
}


}   //  namespace



Battle::Battle(Host& host, std::optional<BattleMap> map, BattleRules rules)
    : m_host(host)
    , m_given(std::move(map))
    , m_map(m_given)
    , m_rules(std::move(rules))
    , m_size(host.picture().size())
    , m_always_since(host.now())
    , m_looked(host.now())
    , m_battle_at(host.now())
    , m_read_at(host.now())
{}

void Battle::alive(){
    if (m_rules.alive){
        m_rules.alive();
    }
}


//  ---- What the screen says

QPoint Battle::place(From from, double x, double y) const{
    const double middle = from == From::LEFT ? 0 : from == From::MIDDLE ? m_size.width() / 2. : m_size.width();
    return QPoint(
        std::clamp((int)std::lround(middle + x * m_size.height()), 0, std::max(0, m_size.width() - 1)),
        std::clamp((int)std::lround(y * m_size.height()), 0, std::max(0, m_size.height() - 1))
    );
}

Screen Battle::look_at(const Part& part){
    const QImage picture = m_host.picture();
    m_size = picture.size();
    const QRect box = QRect(place(part.from, part.left, part.top), place(part.from, part.right, part.bottom)).intersected(picture.rect());
    if (box.width() < 8 || box.height() < 8){
        return Screen(picture, {});
    }
    QImage piece = picture.copy(box);
    piece.setOffset(box.topLeft());
    std::vector<TextLine> lines = m_host.read(piece);
    for (TextLine& line : lines){
        line.box.translate(box.topLeft());
    }
    return Screen(picture, std::move(lines));
}

BattleNumbers Battle::numbers(){
    BattleNumbers ret;
    //  "12/36", in the middle at the top. (Beside it are the life points, without a stroke.)
    ret.kills = look_at({From::MIDDLE, -0.40, 0, 0.32, 0.09}).fraction_in(Area());
    if (ret.kills && ret.kills->first > ret.kills->second){
        ret.kills.reset();
    }
    //  The DP, and "Unit Limit: 5" under it.
    const Screen right = look_at({From::RIGHT, -0.40, 0.65, 0, 0.81});
    static const QRegularExpression LIMIT("[LlI1]imit\\D{0,3}([0-9]{1,2})");
    int limit_top = 0;
    for (const TextLine& line : right.lines()){
        const QRegularExpressionMatch m = LIMIT.match(line.text);
        if (m.hasMatch()){
            ret.units = m.captured(1).toInt();
            limit_top = line.box.top();
        }
    }
    int height = 0;
    for (const TextLine& line : right.lines()){
        const std::optional<int> number = only_number(line.text);
        //  (The largest one above the limit. What is left of that text can be a number too.)
        if (number && line.box.height() > height && (limit_top == 0 || line.box.center().y() < limit_top)){
            ret.cost = number;
            height = line.box.height();
        }
    }
    m_without_numbers = ret.any() ? 0 : m_without_numbers + 1;
    m_read_at = m_host.now();
    if (ret.sure()){
        m_seen = true;
        m_battle_at = m_read_at;
    }
    return ret;
}

void Battle::look_again(){
    if (m_host.now() - m_read_at > GONE_AFTER / 3){
        m_battle_at = std::max(m_battle_at, m_host.now() - GONE_AFTER / 2);
    }
}

bool Battle::there_is_one(double seconds){
    look_again();
    const double end = m_host.now() + seconds;
    for (;;){
        if (numbers().sure()){
            m_over = false;
            return true;
        }
        if (m_host.now() >= end || (m_seen && is_over())){
            return false;
        }
        alive();
        m_host.wait(1000);
    }
}

void Battle::next_screen(){
    if (!m_over && m_seen && !numbers().sure()){
        is_over();
    }
    if (!m_over){
        return;
    }
    m_over = false;
    m_seen = false;
    m_without_numbers = 0;
    m_cards.clear();
    m_field.clear();
    m_high.clear();
    m_always.clear();
    m_map = m_given;
}

bool Battle::is_over(){
    if (m_over || !m_seen){
        return m_over;
    }
    const Screen screen = m_host.look();
    m_looked = m_host.now();
    switch (place_of(screen)){
    case Place::RESULTS:
    case Place::FAILED:
    case Place::STAGE:
    case Place::HOME:
    case Place::START:
        m_over = true;
        break;
    case Place::BATTLE:
        m_battle_at = m_host.now();
        break;
    default:
        //  (A window of the game: who runs the script answers it.)
        m_over = m_host.now() - m_battle_at > GONE_AFTER && !numbers().sure();
        break;
    }
    return m_over;
}

Battle::Bar Battle::bar(){
    //  The DP of each card stands at the same place on it: so the numbers say how wide a card is.
    const Screen screen = look_at({From::RIGHT, -m_size.width() / (double)std::max(1, m_size.height()), 0.795, 0, 0.885});
    const double height = m_size.height();
    std::vector<std::pair<double, int>> found;      //  from the right edge, and the DP
    for (const TextLine& line : screen.lines()){
        const std::optional<int> number = only_number(line.text);
        if (number && *number <= 99){
            found.emplace_back((m_size.width() - line.box.center().x()) / height - CARD_COST, *number);
        }
    }
    Bar ret;
    ret.width = CARD_WIDTH;
    double least = 1e9;
    const auto misses = [&](double width){
        double sum = 0;
        for (const auto& [right, number] : found){
            sum += std::abs(right / width - std::round(right / width));
        }
        return sum;
    };
    for (int cards = 0; cards <= MOST_CARDS; cards++){
        const double width = cards == 0 ? CARD_WIDTH : m_size.width() / height / cards;
        if (cards > 0 && width >= CARD_WIDTH){
            continue;
        }
        //  (Narrower only when that fits better, not as well.)
        const double sum = misses(width) + (cards == 0 ? 0 : 0.05 * (double)found.size());
        if (sum < least){
            least = sum;
            ret.width = width;
        }
    }
    for (const auto& [right, number] : found){
        const int index = (int)std::lround(right / ret.width);
        if (index >= 0 && index < MOST_CARDS && std::abs(right / ret.width - index) < 0.3){
            ret.costs[index] = number;
            ret.seen = std::max(ret.seen, index + 1);
        }
    }
    return ret;
}

QPoint Battle::card_place(const Bar& bar, int index) const{
    return place(From::RIGHT, -(index + 0.5) * bar.width, CARD_MIDDLE);
}

QString Battle::chosen(){
    const Screen screen = look_at({From::LEFT, 0, 0.235, 0.42, 0.315});
    QStringList words;
    for (const TextLine& line : screen.lines_in(Area())){
        if (std::count_if(line.text.begin(), line.text.end(), [](QChar c){ return c.isLetter(); }) > 0){
            words << line.text.trimmed();
        }
    }
    return words.join(" ");
}

void Battle::let_go(){
    //  A touch on the field where nobody stands.
    for (const auto& [x, y] : {std::pair(0.30, 0.13), std::pair(-0.10, 0.13), std::pair(0.45, 0.30), std::pair(0.10, 0.70)}){
        if (chosen().isEmpty() || !there_is_one()){
            return;
        }
        m_host.tap(place(From::MIDDLE, x, y));
        m_host.wait(500);
    }
}

std::optional<int> Battle::choose_card(const QString& who){
    const Bar now = bar();
    const auto touch = [&](int index){
        m_host.tap(card_place(now, index));
        m_host.wait(450);
        return chosen();
    };
    const auto known = std::find(m_cards.begin(), m_cards.end(), who);
    if (known != m_cards.end()){
        const int index = (int)(known - m_cards.begin());
        if (same_name(touch(index), who)){
            return index;
        }
    }
    m_cards.clear();
    const int most = std::min(MOST_CARDS, (int)(m_size.width() / (now.width * m_size.height()) + 0.01));
    QString last;
    for (int index = 0; index < most; index++){
        const QString name = touch(index);
        //  Past the last card a touch goes to the field: nothing is chosen then, or what is chosen stays.
        if (index >= now.seen && (name.isEmpty() || name == last)){
            break;
        }
        m_cards.push_back(name);
        if (same_name(name, who)){
            m_cards.back() = who;
            return index;
        }
        //  The battle can end in the meantime, and on the next page a button can be where the cards were.
        if (!there_is_one(1)){
            m_cards.clear();
            break;
        }
        last = name;
    }
    return std::nullopt;
}

QStringList Battle::cards(){
    m_cards.clear();
    if (!there_is_one()){
        return QStringList();
    }
    choose_card(QString());
    let_go();
    QStringList ret;
    for (const QString& name : m_cards){
        const QString known = operator_name(name);
        ret << (known.isEmpty() ? name : known);
    }
    return ret;
}

bool Battle::know_map(){
    if (m_map){
        return true;
    }
    if (!there_is_one()){
        return false;
    }
    //  Any card will do that has enough tiles; with more of them it is surer.
    const Bar now = bar();
    std::vector<QImage> pictures;
    for (int index = 0; index < std::clamp(now.seen, 3, 6) && !m_map; index++){
        if (!there_is_one()){
            return false;
        }
        m_host.tap(card_place(now, index));
        m_host.wait(900);
        pictures.push_back(m_host.picture());
        m_map = find_map(pictures);
    }
    if (m_map){
        m_host.log("Worked out where the tiles are: " + m_map->text() + ".");
    }
    let_go();
    return m_map.has_value();
}

QImage Battle::tiles_picture(){
    if (!know_map() || !there_is_one()){
        return QImage();
    }
    m_host.tap(card_place(bar(), 0));
    m_host.wait(900);
    const QImage picture = m_host.picture();
    let_go();
    return draw_tiles(picture, *m_map, Look::CARD);
}

bool Battle::says_paused(){
    const Screen middle = look_at({From::MIDDLE, -0.6, 0.3, 0.6, 0.7});
    return middle.says("PAUSE") || middle.says("PAUSED");
}
bool Battle::is_paused(){
    if (says_paused()){
        return true;
    }
    //  Whatever it says: then nothing moves, not even the bar of the DP.
    const QImage before = m_host.picture();
    m_host.wait(500);
    const QImage after = m_host.picture();
    if (before.isNull() || before.size() != after.size()){
        return false;
    }
    int moved = 0;
    for (int y = after.height() / 10; y < after.height() * 4 / 5; y += 4){
        for (int x = 0; x < after.width(); x += 4){
            const QRgb a = before.pixel(x, y);
            const QRgb b = after.pixel(x, y);
            moved += std::abs(qRed(a) - qRed(b)) + std::abs(qGreen(a) - qGreen(b)) + std::abs(qBlue(a) - qBlue(b)) > 60;
        }
    }
    return moved <= 3;
}

bool Battle::pause(bool on){
    //  (On a paused screen the numbers can be too dark to read. A page that stands still is no pause.)
    if (!there_is_one() && !(m_paused && says_paused())){
        m_paused = false;
        return false;
    }
    look_again();
    for (int turn = 0; turn < 2; turn++){
        if (is_paused() == on){
            m_paused = on;
            return true;
        }
        m_host.tap(place(From::RIGHT, -0.111, 0.074));
        m_host.wait(600);
    }
    if (is_paused() != on){
        return false;
    }
    m_paused = on;
    return true;
}
void Battle::go_on(){
    if (m_paused){
        pause(false);
    }
}


//  ---- Waiting

bool Battle::over_after(double seconds){
    const double end = m_host.now() + seconds;
    do{
        m_host.wait(std::clamp((int)((end - m_host.now()) * 1000), 50, 1000));
        alive();
        //  The skills that are used each time. (A look at one takes a moment, in which time goes slowly.)
        if (!m_always.empty() && m_host.now() - m_always_since > 12){
            const std::vector<Order> all = m_always;
            for (const Order& one : all){
                use_skill(one, false);
            }
            m_always_since = m_host.now();
        }
        if (m_over){
            return true;
        }
        if ((m_without_numbers >= 3 || m_host.now() - m_looked > 20) && is_over()){
            return true;
        }
    }while (m_host.now() < end);
    return false;
}

bool Battle::wait_for_end(double seconds){
    look_again();
    const double end = m_host.now() + seconds;
    while (m_host.now() < end){
        //  (The numbers say soonest that it is over.)
        numbers();
        if (over_after(4)){
            return true;
        }
    }
    return false;
}

Battle::Done Battle::wait_until(const Order& order){
    if (order.kind == Order::Kind::WAIT){
        return over_after(order.seconds) ? Done{true, true, QString()} : Done{};
    }
    const bool kills = order.kind == Order::Kind::KILLS;
    const double end = m_host.now() + m_rules.seconds_a_wait;
    while (m_host.now() < end){
        const BattleNumbers seen = numbers();
        if (kills ? seen.kills && seen.kills->first >= order.number : seen.cost && *seen.cost >= order.number){
            return Done{};
        }
        if (over_after(0.7)){
            return Done{false, true, "the battle is over"};
        }
    }
    return Done{false, false, QString("it did not come to %1 in %2 minutes").arg(kills ? QString("%1 kills").arg(order.number) : QString("%1 DP").arg(order.number)).arg((int)(m_rules.seconds_a_wait / 60))};
}


//  ---- The orders

Battle::Done Battle::deploy(const Order& order){
    const Tile tile = order.tile.value_or(Tile{});
    const double end = m_host.now() + m_rules.seconds_an_order;
    //  (That takes a card that there is enough DP for.)
    while (!know_map()){
        if (m_host.now() > end || m_over){
            return {false, m_over, "it does not see where the tiles are. Give the map (map 11x7 camera 2)"};
        }
        if (over_after(3)){
            return {false, true, "the battle is over"};
        }
    }
    QString why = "the game does not take it";
    for (;;){
        if (m_host.now() > end || m_over){
            let_go();
            return {false, m_over, why};
        }
        const BattleNumbers before = numbers();
        const bool device = operator_name(order.who).isEmpty();
        if (!before.sure()){
            why = "the battle is not on the screen";
            if (over_after(1)){
                return {false, true, "the battle is over"};
            }
            continue;
        }
        //  (Most devices take no place in it.)
        if (!device && before.units && *before.units <= 0){
            why = "the unit limit is reached";
            if (over_after(3)){
                return {false, true, "the battle is over"};
            }
            continue;
        }
        const std::optional<int> index = choose_card(order.who);
        if (!index){
            why = "its card is not there";
            let_go();
            if (over_after(3)){
                return {false, true, "the battle is over"};
            }
            continue;
        }
        //  The camera turns to the side.
        m_host.wait(500);
        const QImage picture = m_host.picture();
        m_size = picture.size();
        const std::optional<double> low_part = lit_part(picture, *m_map, tile, false);
        const std::optional<double> high_part = lit_part(picture, *m_map, tile, true);
        const bool high = m_map->is_high(tile).value_or(high_part.value_or(0) > low_part.value_or(0));
        const std::optional<double> green = high ? high_part : low_part;
        const Bar now = bar();
        const auto cost = now.costs.find(*index);
        const bool too_dear = before.cost && cost != now.costs.end() && *before.cost < cost->second;
        //  Not enough DP, someone stands there, or it is no place for this one. Of a tile behind the operator at the left
        //  only the DP can be known: the game says the rest.
        if (green ? *green < LIT : too_dear){
            why = too_dear
                ? QString("there is not enough DP (%1 of %2)").arg(*before.cost).arg(cost->second)
                : QString("tile %1 does not turn green for it").arg(tile_name(tile));
            let_go();
            if (over_after(2)){
                return {false, true, "the battle is over"};
            }
            continue;
        }

        const QPoint card = card_place(now, *index);
        const QPoint there = tile_place(*m_map, tile, high, Look::CARD, m_size);
        m_host.swipe(card.x(), card.y(), there.x(), there.y(), 800);
        m_host.wait(500);
        const int far_enough = (int)(m_size.height() * 0.30);
        const QPoint toward = there + (
            order.facing == Facing::UP ? QPoint(0, -far_enough) :
            order.facing == Facing::DOWN ? QPoint(0, far_enough) :
            order.facing == Facing::LEFT ? QPoint(-far_enough, 0) : QPoint(far_enough, 0)
        );
        const auto face = [&]{
            m_host.swipe(
                there.x(), there.y(),
                std::clamp(toward.x(), 1, m_size.width() - 2), std::clamp(toward.y(), 1, m_size.height() - 2), 400
            );
            m_host.wait(700);
        };
        const auto takes_a_place = [&]{
            const BattleNumbers after = numbers();
            return after.units && before.units && *after.units < *before.units;
        };
        face();
        bool ok = takes_a_place();
        if (!ok && !chosen().isEmpty() && there_is_one()){
            face();
            ok = takes_a_place();
        }
        //  A device takes no place, and somebody else can have fallen in these seconds.
        if (!ok){
            ok = stands_there(order.who, tile, high);
        }
        if (ok){
            m_field[order.who] = tile;
            m_high[order.who] = high;
            if (*index < (int)m_cards.size()){
                m_cards.erase(m_cards.begin() + *index);
            }
            return {};
        }
        why = "it was dragged there, but the game does not show it on the field";
        let_go();
        if (over_after(1)){
            return {false, true, "the battle is over"};
        }
    }
}

bool Battle::stands_there(const QString& who, const Tile& tile, bool high){
    let_go();
    if (!there_is_one()){
        return false;
    }
    m_host.tap(tile_place(*m_map, tile, high, Look::FIELD, m_size));
    m_host.wait(600);
    const bool ret = same_name(chosen(), who);
    let_go();
    return ret;
}

QString Battle::choose_unit(const Order& order, Tile& tile){
    if (order.tile){
        tile = *order.tile;
    }else{
        const auto iter = m_field.find(order.who);
        if (iter == m_field.end()){
            return "it is not on the field";
        }
        tile = iter->second;
    }
    if (!know_map()){
        return "it does not see where the tiles are. Give the map (map 11x7 camera 2)";
    }
    bool high = m_map->is_high(tile).value_or(false);
    for (const auto& [name, where] : m_field){
        if (where == tile){
            high = m_high[name];
        }
    }
    if (!there_is_one(3)){
        return "the battle is not on the screen";
    }
    for (int turn = 0; turn < 2; turn++){
        m_host.tap(tile_place(*m_map, tile, high, Look::FIELD, m_size));
        m_host.wait(600);
        const QString name = chosen();
        if (name.isEmpty()){
            continue;
        }
        if (!order.who.isEmpty() && !same_name(name, order.who)){
            let_go();
            return QString("%1 stands there").arg(name);
        }
        return QString();
    }
    return QString("nobody stands on tile %1").arg(tile_name(tile));
}

Battle::Done Battle::use_skill(const Order& order, bool wait){
    const double end = m_host.now() + m_rules.seconds_an_order;
    for (;;){
        Tile tile;
        const QString why = choose_unit(order, tile);
        if (!why.isEmpty()){
            return {false, is_over(), why};
        }
        const QPoint button = skill_button(*m_map, tile, m_size);
        const double x = button.x() / (double)m_size.height();
        const double y = button.y() / (double)m_size.height();
        const Screen around = look_at({From::LEFT, x - 0.13, y - 0.12, x + 0.13, y + 0.13});
        if (around.says("STOP")){
            //  It is at work already: a touch would end it.
            let_go();
            return {};
        }
        const bool charging = around.fraction_in(Area()).has_value() && !around.says("READY");
        if (!charging){
            m_host.tap(button);
            m_host.wait(500);
            let_go();
            return {};
        }
        let_go();
        if (!wait){
            return {};
        }
        if (m_host.now() > end){
            return {false, false, "its skill is not ready"};
        }
        if (over_after(2)){
            return {false, true, "the battle is over"};
        }
    }
}

Battle::Done Battle::retreat(const Order& order){
    Tile tile;
    const QString why = choose_unit(order, tile);
    if (!why.isEmpty()){
        return {false, is_over(), why};
    }
    m_host.tap(retreat_button(*m_map, tile, m_size));
    m_host.wait(700);
    if (!chosen().isEmpty()){
        let_go();
        return {false, false, "the game does not show that it left"};
    }
    std::erase_if(m_field, [&](const auto& one){ return one.second == tile; });
    std::erase_if(m_always, [&](const Order& one){
        return one.tile ? *one.tile == tile : !m_field.contains(one.who);
    });
    m_cards.clear();
    return {};
}

Battle::Done Battle::speed(int number){
    const auto now = [&]() -> std::optional<int>{
        static const QRegularExpression SPEED("([12])\\s*[xX\\x{00D7}]");
        const Screen corner = look_at({From::RIGHT, -0.36, 0, -0.17, 0.13});
        for (const TextLine& line : corner.lines()){
            const QRegularExpressionMatch m = SPEED.match(line.text);
            if (m.hasMatch()){
                return m.captured(1).toInt();
            }
        }
        return std::nullopt;
    };
    for (int turn = 0; turn < 3; turn++){
        const std::optional<int> is = now();
        if (is && *is == number){
            return {};
        }
        if (is){
            m_host.tap(place(From::RIGHT, -0.254, 0.0625));
        }
        m_host.wait(600);
    }
    return {false, false, "the speed was not read"};
}

Battle::Done Battle::touch(const QPoint& point){
    if (m_rules.refuse){
        const QString no = m_rules.refuse(m_host.look(), point);
        if (!no.isEmpty()){
            return {false, false, no};
        }
    }
    m_host.tap(point);
    m_host.wait(800);
    return {};
}

Battle::Done Battle::touch_words(const Order& order){
    const bool only_see = order.kind == Order::Kind::SEE_WORDS;
    const double end = m_host.now() + order.seconds;
    do{
        const Screen screen = m_host.look();
        m_size = screen.picture().size();
        std::optional<Found> found = screen.find(order.words);
        if (!found){
            found = screen.find(order.words, Area(), Match::PART);
        }
        if (only_see && (found || screen.says(order.words))){
            return {};
        }
        if (!only_see && found){
            const QString no = m_rules.refuse ? m_rules.refuse(screen, found->middle()) : QString();
            if (!no.isEmpty()){
                return {false, false, no};
            }
            m_host.tap(*found);
            m_host.wait(800);
            return {};
        }
        if (only_see){
            //  (Also with the skills that are used each time, and after the end of the battle.)
            over_after(0.7);
        }else{
            alive();
            m_host.wait(700);
        }
    }while (m_host.now() < end);
    return {false, false, QString("the screen does not say \"%1\"").arg(order.words)};
}

Battle::Done Battle::run(const Order& order){
    alive();
    look_again();
    switch (order.kind){
    case Order::Kind::TOUCH_WORDS:
    case Order::Kind::TOUCH_PLACE:
    case Order::Kind::SWIPE:
        next_screen();
        break;
    case Order::Kind::WAIT:
    case Order::Kind::SEE_WORDS:
        break;
    case Order::Kind::KILLS:
    case Order::Kind::COST:
    case Order::Kind::END:
        if (m_seen && !m_over){
            break;      //  (These see for themselves when it is gone.)
        }
        [[fallthrough]];
    default:
        //  (It can still be loading.)
        if (m_over || !there_is_one(m_seen ? 5 : 60)){
            return order.kind == Order::Kind::END && m_over ? Done{} : Done{false, m_over, m_over ? "the battle is over" : "there is no battle on the screen"};
        }
        break;
    }
    switch (order.kind){
    case Order::Kind::KILLS:
    case Order::Kind::COST:
    case Order::Kind::WAIT:
        return wait_until(order);
    case Order::Kind::END:
        return wait_for_end(order.seconds) ? Done{} : Done{false, false, "the battle does not end"};
    case Order::Kind::DEPLOY:
        return deploy(order);
    case Order::Kind::SKILL:
        return use_skill(order, true);
    case Order::Kind::KEEP_SKILL:
        m_always.push_back(order);
        return {};
    case Order::Kind::RETREAT:
        return retreat(order);
    case Order::Kind::SPEED:
        return speed(order.number);
    case Order::Kind::TOUCH_WORDS:
    case Order::Kind::SEE_WORDS:
        return touch_words(order);
    case Order::Kind::TOUCH_PLACE:
        return touch(QPoint((int)(order.from.x() * (m_size.width() - 1)), (int)(order.from.y() * (m_size.height() - 1))));
    case Order::Kind::SWIPE:{
        const QPoint from((int)(order.from.x() * (m_size.width() - 1)), (int)(order.from.y() * (m_size.height() - 1)));
        const QPoint to((int)(order.to.x() * (m_size.width() - 1)), (int)(order.to.y() * (m_size.height() - 1)));
        if (m_rules.refuse){
            const QString no = m_rules.refuse(m_host.look(), from);
            if (!no.isEmpty()){
                return {false, false, no};
            }
        }
        m_host.swipe(from.x(), from.y(), to.x(), to.y(), 500);
        m_host.wait(800);
        return {};
    }
    }
    return {};
}


}
}
}
