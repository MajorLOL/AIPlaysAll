/*  AIPlaysAll Arknights: battles written down as lines of text
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <QRegularExpression>
#include "AIPlaysAll_PhoneGame.h"
#include "AIPlaysAll_ArknightsOperators.h"
#include "AIPlaysAll_ArknightsScript.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{


namespace{


const char* facing_name(Facing facing){
    switch (facing){
    case Facing::UP:    return "up";
    case Facing::DOWN:  return "down";
    case Facing::LEFT:  return "left";
    case Facing::RIGHT: return "right";
    }
    return "";
}

//  A line in pieces: words, colons, and what stands in quotes as one piece.
struct Piece{
    QString text;
    bool quoted = false;
};

//  Nothing: a quote is not closed.
std::optional<std::vector<Piece>> pieces_of(const QString& line){
    std::vector<Piece> ret;
    QString word;
    const auto end_word = [&]{
        if (!word.isEmpty()){
            ret.push_back(Piece{word, false});
            word.clear();
        }
    };
    for (qsizetype c = 0; c < line.size(); c++){
        const QChar letter = line[c];
        //  (Also the quotes that a text editor makes of them.)
        if (letter == '"' || letter == QChar(0x201C) || letter == QChar(0x201D)){
            end_word();
            qsizetype end = c + 1;
            while (end < line.size() && line[end] != '"' && line[end] != QChar(0x201C) && line[end] != QChar(0x201D)){
                end++;
            }
            if (end >= line.size()){
                return std::nullopt;
            }
            ret.push_back(Piece{line.mid(c + 1, end - c - 1).trimmed(), true});
            c = end;
        }else if (letter.isSpace() || letter == ':'){
            end_word();
            if (letter == ':'){
                ret.push_back(Piece{":", false});
            }
        }else{
            word += letter;
        }
    }
    end_word();
    return ret;
}

//  Without what stands after a # that is not in quotes.
QString without_comment(const QString& line){
    bool quoted = false;
    for (qsizetype c = 0; c < line.size(); c++){
        if (line[c] == '"'){
            quoted = !quoted;
        }else if (line[c] == '#' && !quoted){
            return line.left(c);
        }
    }
    return line;
}


struct Mistake{
    QString why;
};

class Reader{
public:
    explicit Reader(const QStringList& field)
        : m_field(field)
        , m_start(field)
    {}

    Script read(const QString& text){
        const QStringList lines = text.split('\n');
        for (qsizetype c = 0; c < lines.size(); c++){
            m_line = (int)c + 1;
            const QString line = without_comment(lines[c]).trimmed();
            if (line.isEmpty()){
                continue;
            }
            try{
                read_line(line);
            }catch (const Mistake& mistake){
                m_script.mistakes << QString("Line %1: %2").arg(m_line).arg(mistake.why);
            }
        }
        for (const StageScript& stage : m_script.stages){
            if (!stage.stage.isEmpty() && stage.orders.empty()){
                m_script.mistakes << QString("Line %1: there are no orders for stage %2.").arg(stage.line).arg(stage.stage);
            }
        }
        return std::move(m_script);
    }

private:
    StageScript& stage(){
        if (m_script.stages.empty()){
            StageScript first;
            first.line = m_line;
            m_script.stages.push_back(std::move(first));
        }
        return m_script.stages.back();
    }
    void add(Order order){
        order.line = m_line;
        stage().orders.push_back(std::move(order));
    }

    bool next_is(const char* word) const{
        return m_at < m_pieces.size() && !m_pieces[m_at].quoted && m_pieces[m_at].text.compare(QString(word), Qt::CaseInsensitive) == 0;
    }
    bool skip(const char* word){
        if (next_is(word)){
            m_at++;
            return true;
        }
        return false;
    }
    Piece next(const char* what){
        if (m_at >= m_pieces.size()){
            throw Mistake{QString("%1 is missing.").arg(QString(what))};
        }
        return m_pieces[m_at++];
    }
    void nothing_more(){
        if (m_at < m_pieces.size()){
            throw Mistake{QString("\"%1\" does not belong here.").arg(m_pieces[m_at].text)};
        }
    }
    int number(const char* what, int least, int most){
        const Piece piece = next(what);
        bool ok = false;
        const int ret = piece.text.toInt(&ok);
        if (!ok || ret < least || ret > most){
            throw Mistake{QString("%1 has to be a number from %2 to %3, not \"%4\".").arg(QString(what)).arg(least).arg(most).arg(piece.text)};
        }
        return ret;
    }
    double seconds(){
        const Piece piece = next("The number of seconds");
        bool ok = false;
        const double ret = piece.text.toDouble(&ok);
        if (!ok || !(ret >= 0 && ret <= 7200)){
            throw Mistake{QString("\"%1\" is no number of seconds.").arg(piece.text)};
        }
        if (!skip("seconds") && !skip("second")){
            skip("s");
        }
        return ret;
    }
    static std::optional<Tile> tile_in(const Piece& piece){
        static const QRegularExpression TILE("^(\\d{1,2}),(\\d{1,2})$");
        const QRegularExpressionMatch m = TILE.match(piece.text);
        if (piece.quoted || !m.hasMatch()){
            return std::nullopt;
        }
        return Tile{m.captured(1).toInt(), m.captured(2).toInt()};
    }
    void check_tile(const Tile& tile){
        const BattleMap most{MOST_COLUMNS, MOST_ROWS, 1, {}};
        const std::optional<BattleMap>& map = stage().map;
        if (!most.has(tile) || (map && !map->has(tile))){
            throw Mistake{
                map
                    ? QString("the map has no tile %1: it has %2 columns and %3 rows.").arg(tile_name(tile)).arg(map->columns).arg(map->rows)
                    : QString("there is no tile %1 (column,row, counted from the top left).").arg(tile_name(tile))
            };
        }
    }
    QPointF place(){
        static const QRegularExpression PLACE("^(\\d{1,3}(?:\\.\\d+)?)%,(\\d{1,3}(?:\\.\\d+)?)%$");
        const Piece piece = next("A place (such as 50%,80%)");
        const QRegularExpressionMatch m = PLACE.match(piece.text);
        const QPointF ret(m.captured(1).toDouble() / 100, m.captured(2).toDouble() / 100);
        if (!m.hasMatch() || ret.x() > 1 || ret.y() > 1){
            throw Mistake{QString("\"%1\" is no place: write it as 50%,80% (from the left, from the top).").arg(piece.text)};
        }
        return ret;
    }
    //  A name in quotes can be anything (a device). One without quotes has to be an operator, and goes on until
    //  the tile or the end of the line.
    QString name(){
        const Piece first = next("A name");
        if (first.quoted){
            const QString known = operator_name(first.text);
            return known.isEmpty() ? first.text : known;
        }
        QString words = first.text;
        while (m_at < m_pieces.size() && !m_pieces[m_at].quoted && !tile_in(m_pieces[m_at])){
            words += " " + m_pieces[m_at++].text;
        }
        const QString known = operator_name(words);
        if (known.isEmpty()){
            throw Mistake{QString("no operator is called \"%1\". Put the name of a device in quotes.").arg(words)};
        }
        return known;
    }
    //  Who is on the field: by the name or by the tile.
    void unit(Order& order){
        if (m_at < m_pieces.size()){
            order.tile = tile_in(m_pieces[m_at]);
        }
        if (order.tile){
            m_at++;
            check_tile(*order.tile);
            return;
        }
        order.who = name();
        if (!m_field.contains(order.who)){
            throw Mistake{QString("%1 is not on the field yet: deploy comes first.").arg(order.who)};
        }
    }

    void read_line(const QString& line){
        const std::optional<std::vector<Piece>> pieces = pieces_of(line);
        if (!pieces){
            throw Mistake{"a quote is not closed."};
        }
        m_pieces = *pieces;
        m_at = 0;
        if (skip("stage")){
            StageScript next_stage;
            next_stage.stage = next("The name of the stage").text.toUpper();
            next_stage.line = m_line;
            nothing_more();
            if (!m_script.stages.empty() && m_script.stages.front().stage.isEmpty()){
                throw Mistake{"the lines above the first stage belong to no stage. Put them under it."};
            }
            next_stage.map = map_of_stage(next_stage.stage);
            m_script.stages.push_back(std::move(next_stage));
            m_field = m_start;
            return;
        }
        if (skip("map")){
            static const QRegularExpression SIZE("^(\\d{1,2})[xX](\\d{1,2})$");
            const Piece size = next("The size of the map (such as 11x7)");
            const QRegularExpressionMatch m = SIZE.match(size.text);
            BattleMap map;
            map.columns = m.captured(1).toInt();
            map.rows = m.captured(2).toInt();
            if (!m.hasMatch() || map.columns < 1 || map.columns > MOST_COLUMNS || map.rows < 1 || map.rows > MOST_ROWS){
                throw Mistake{QString("\"%1\" is no size of a map: write columns x rows, such as 11x7.").arg(size.text)};
            }
            if (!skip("camera")){
                throw Mistake{"camera and its number are missing, such as: map 11x7 camera 2."};
            }
            map.camera = number("The camera", 1, CAMERAS);
            nothing_more();
            stage().map = std::move(map);
            return;
        }
        //  What it waits for can stand in front of an order.
        if (skip("at") || skip("after")){
            Order order;
            if (next_is("cost")){
                m_at++;
                order.kind = Order::Kind::COST;
                order.number = number("The DP", 1, 999);
            }else{
                const Piece amount = next("A number");
                bool ok = false;
                const double value = amount.text.toDouble(&ok);
                if (!ok || value < 0 || value > 7200){
                    throw Mistake{QString("\"%1\" is no number.").arg(amount.text)};
                }
                const QString unit = next("What to wait for (kills, DP or seconds)").text.toLower();
                if (unit == "kills" || unit == "kill"){
                    order.kind = Order::Kind::KILLS;
                }else if (unit == "dp" || unit == "cost"){
                    order.kind = Order::Kind::COST;
                }else if (unit == "seconds" || unit == "second" || unit == "s"){
                    order.kind = Order::Kind::WAIT;
                    order.seconds = value;
                }else{
                    throw Mistake{QString("\"%1\": it can wait for kills, DP or seconds.").arg(unit)};
                }
                order.number = (int)value;
            }
            add(order);
            skip(":");
            if (m_at >= m_pieces.size()){
                return;
            }
        }
        read_order();
        nothing_more();
    }

    void read_order(){
        Order order;
        if (skip("deploy")){
            order.kind = Order::Kind::DEPLOY;
            order.who = name();
            const Piece where = next("The tile (column,row)");
            order.tile = tile_in(where);
            if (!order.tile){
                throw Mistake{QString("\"%1\" is no tile: write column,row, such as 4,5.").arg(where.text)};
            }
            check_tile(*order.tile);
            //  (A device can be without a direction.)
            for (const Facing facing : {Facing::UP, Facing::DOWN, Facing::LEFT, Facing::RIGHT}){
                if (skip(facing_name(facing))){
                    order.facing = facing;
                    break;
                }
            }
            if (!m_field.contains(order.who)){
                m_field << order.who;
            }
        }else if (skip("always")){
            if (!skip("skill")){
                throw Mistake{"after always comes skill and a name."};
            }
            order.kind = Order::Kind::KEEP_SKILL;
            unit(order);
        }else if (skip("skill")){
            order.kind = Order::Kind::SKILL;
            unit(order);
        }else if (skip("retreat")){
            order.kind = Order::Kind::RETREAT;
            unit(order);
            m_field.removeAll(order.who);
        }else if (skip("speed")){
            order.kind = Order::Kind::SPEED;
            order.number = number("The speed", 1, 2);
        }else if (skip("wait")){
            if (skip("for")){
                skip("the");
                if (skip("end")){
                    order.kind = Order::Kind::END;
                    order.seconds = m_at < m_pieces.size() ? seconds() : 3600;
                }else{
                    order.kind = Order::Kind::SEE_WORDS;
                    order.words = words();
                    order.seconds = m_at < m_pieces.size() ? seconds() : 60;
                }
            }else{
                order.kind = Order::Kind::WAIT;
                order.seconds = seconds();
            }
        }else if (skip("touch") || skip("tap")){
            if (m_at < m_pieces.size() && m_pieces[m_at].quoted){
                order.kind = Order::Kind::TOUCH_WORDS;
                order.words = words();
                order.seconds = m_at < m_pieces.size() ? seconds() : 20;
            }else{
                order.kind = Order::Kind::TOUCH_PLACE;
                order.from = place();
            }
        }else if (skip("swipe")){
            order.kind = Order::Kind::SWIPE;
            order.from = place();
            order.to = place();
        }else{
            throw Mistake{QString("\"%1\" is no order.").arg(m_pieces[m_at].text)};
        }
        add(std::move(order));
    }
    QString words(){
        const Piece piece = next("Words in quotes");
        if (!piece.quoted || piece.text.isEmpty()){
            throw Mistake{"the words have to stand in quotes."};
        }
        return piece.text;
    }

    QStringList m_field;
    const QStringList m_start;
    Script m_script;
    int m_line = 0;
    std::vector<Piece> m_pieces;
    size_t m_at = 0;
};


}   //  namespace



QString Order::text() const{
    const QString unit = tile && who.isEmpty() ? tile_name(*tile) : "\"" + who + "\"";
    const auto place = [](const QPointF& point){ return QString("%1%,%2%").arg(point.x() * 100).arg(point.y() * 100); };
    switch (kind){
    case Kind::KILLS:       return QString("at %1 kills").arg(number);
    case Kind::COST:        return QString("at %1 DP").arg(number);
    case Kind::WAIT:        return QString("wait %1").arg(seconds);
    case Kind::DEPLOY:      return QString("deploy \"%1\" %2 %3").arg(who, tile ? tile_name(*tile) : QString(), QString(facing_name(facing)));
    case Kind::SKILL:       return "skill " + unit;
    case Kind::KEEP_SKILL:  return "always skill " + unit;
    case Kind::RETREAT:     return "retreat " + unit;
    case Kind::SPEED:       return QString("speed %1").arg(number);
    case Kind::TOUCH_WORDS: return QString("touch \"%1\"").arg(words);
    case Kind::TOUCH_PLACE: return "touch " + place(from);
    case Kind::SWIPE:       return "swipe " + place(from) + " " + place(to);
    case Kind::SEE_WORDS:   return QString("wait for \"%1\"").arg(words);
    case Kind::END:         return "wait for the end";
    }
    return QString();
}


Script read_script(const QString& text, const QStringList& field){
    return Reader(field).read(text);
}

namespace{

const std::vector<QString>& operator_names(){
    static const std::vector<QString> NAMES = []{
        std::vector<QString> ret;
        for (const OperatorFact& fact : operator_facts()){
            ret.push_back(QString::fromUtf8(fact.name));
        }
        return ret;
    }();
    return NAMES;
}

}   //  namespace

bool same_name(const QString& read, const QString& name){
    //  (Beside all the others: "Ch'en" is not "Ch'en the Holungday" that was read badly.)
    std::vector<QString> names = operator_names();
    auto iter = std::find(names.begin(), names.end(), name);
    if (iter == names.end()){
        iter = names.insert(names.end(), name);
    }
    const std::optional<size_t> found = PhoneGame::closest_name(read, names);
    return found && names[*found] == name;
}

QString operator_name(const QString& written){
    const std::optional<size_t> found = PhoneGame::closest_name(written, operator_names());
    return found ? operator_names()[*found] : QString();
}


}
}
}
