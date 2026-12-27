/*  AIPlaysAll Arknights: where the tiles of a battle are on the screen
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The camera is that of Arknights-Tile-Pos (MIT, Copyright (c) 2022
 *  yuanyan3060, https://github.com/yuanyan3060/Arknights-Tile-Pos).
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <QFile>
#include <QPainter>
#include <QRegularExpression>
#include "AIPlaysAll_ArknightsMap.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{


namespace{


struct Point3{
    double x = 0;
    double y = 0;
    double z = 0;
};
struct Camera{
    Point3 field;
    Point3 side;
};
//  In tiles, from the middle of the map. (The game has eleven; those that differ less than a pixel are one here.)
const std::array<Camera, CAMERAS> CAMERA_PLACES{{
    {{0, -4.31, -7.74}, {0.594, -4.81, -8.622}},
    {{0, -4.81, -7.76}, {0.598, -5.31, -8.642}},
    {{0, -5.08, -8.04}, {0.646, -5.58, -8.918}},
    {{0, -5.60, -8.92}, {0.799, -6.10, -9.784}},
    {{0, -6.10, -9.76}, {0.945, -6.60, -10.612}},
    {{0, -6.60, -10.63}, {1.096, -7.10, -11.469}},
    {{0, -6.80, -10.978}, {1.156, -7.30, -11.811}},
}};

constexpr double PI = 3.14159265358979323846;
//  A high tile stands this much toward the camera.
constexpr double HIGH = -0.4;

Point3 place_in_world(const BattleMap& map, const Tile& tile, bool high){
    return Point3{
        tile.column - 1 - (map.columns - 1) / 2.,
        (map.rows - 1) / 2. - (tile.row - 1),
        high ? HIGH : 0,
    };
}

//  Where a point of the world is on the screen; "moved": the camera went along with a unit there.
QPointF on_screen(const Point3& point, int camera, bool side, const Point3& moved, const QSize& screen){
    const Camera& places = CAMERA_PLACES[std::clamp(camera, 1, CAMERAS) - 1];
    const Point3& eye = side ? places.side : places.field;
    const double width = std::max(1, screen.width());
    const double height = std::max(1, screen.height());
    //  On a screen that is less wide than 16:9 the camera stands further back.
    const double back = std::max(0., (height / width - 9. / 16) / (3. / 4 - 9. / 16));
    double x = point.x - eye.x - moved.x;
    double y = point.y - (eye.y - 1.4 * back) - moved.y;
    double z = point.z - (eye.z - 2.8 * back);
    if (side){
        const double turn = 10 * PI / 180;
        const double turned = std::cos(turn) * x + std::sin(turn) * z;
        z = std::cos(turn) * z - std::sin(turn) * x;
        x = turned;
    }
    const double tilt = 30 * PI / 180;
    const double up = std::cos(tilt) * y - std::sin(tilt) * z;
    const double depth = std::sin(tilt) * y + std::cos(tilt) * z;
    const double zoom = 1 / std::tan(20 * PI / 180);
    return QPointF(
        width / 2 + x * zoom / depth * height / 2,
        height / 2 - up * zoom / depth * height / 2
    );
}

QPointF tile_point(const BattleMap& map, const Tile& tile, bool high, Look look, const QSize& screen, double right = 0, double down = 0){
    Point3 point = place_in_world(map, tile, high);
    Point3 moved;
    if (look == Look::UNIT){
        moved.x = point.x;
        moved.y = point.y;
    }
    point.x += right;
    point.y -= down;
    return on_screen(point, map.camera, look != Look::FIELD, moved, screen);
}

QPoint button_beside(const BattleMap& map, const Tile& tile, double sign, const QSize& screen){
    const Point3 unit = place_in_world(map, tile, false);
    const Point3 button{unit.x + sign * 1.31434, unit.y - sign * 1.31434, -0.39679};
    return on_screen(button, map.camera, true, Point3{unit.x, unit.y, 0}, screen).toPoint();
}


//  ---- The green tiles

//  The part of the screen where nothing lies over the field while a card is chosen: not the operator at the left, the
//  numbers at the top and the cards at the bottom. In parts of the height, but the width of the left part.
bool is_field(const QPoint& point, const QSize& screen){
    return point.x() >= screen.width() / 2 - screen.height() * 0.25 && point.x() < screen.width()
        && point.y() >= screen.height() * 0.13 && point.y() < screen.height() * 0.80
        && !(point.x() > screen.width() - screen.height() * 0.32 && point.y() > screen.height() * 0.67);
}
bool is_green(QRgb pixel){
    const int red = qRed(pixel);
    const int green = qGreen(pixel);
    const int blue = qBlue(pixel);
    return green > 70 && green * 20 > red * 27 && green * 20 > blue * 27;
}

struct Lit{
    double part = 0;
    int seen = 0;       //  points of the tile that are on the free part of the screen
};
constexpr int ACROSS = 9;

Lit look_at_tile(const QImage& picture, const BattleMap& map, const Tile& tile, bool high){
    Lit ret;
    int green = 0;
    for (int i = 0; i < ACROSS; i++){
        for (int j = 0; j < ACROSS; j++){
            const QPoint point = tile_point(
                map, tile, high, Look::CARD, picture.size(),
                -0.45 + 0.9 * i / (ACROSS - 1), -0.45 + 0.9 * j / (ACROSS - 1)
            ).toPoint();
            if (!is_field(point, picture.size())){
                continue;
            }
            ret.seen++;
            green += is_green(picture.pixel(point));
        }
    }
    ret.part = ret.seen > 0 ? (double)green / ret.seen : 0;
    return ret;
}


const std::map<QString, BattleMap>& all_maps(){
    static const std::map<QString, BattleMap> MAPS = []{
        std::map<QString, BattleMap> ret;
        QFile file(":/aiplaysall/arknights-maps.txt");
        if (!file.open(QIODevice::ReadOnly)){
            return ret;
        }
        static const QRegularExpression LINE("^(\\S+) (\\d+)x(\\d+)c(\\d) ([0-9a-f]+)$");
        for (const QByteArray& raw : file.readAll().split('\n')){
            const QRegularExpressionMatch m = LINE.match(QString::fromUtf8(raw).trimmed());
            if (!m.hasMatch()){
                continue;
            }
            BattleMap map;
            map.columns = m.captured(2).toInt();
            map.rows = m.captured(3).toInt();
            map.camera = m.captured(4).toInt();
            const QString bits = m.captured(5);
            const int tiles = map.columns * map.rows;
            if (map.camera < 1 || map.camera > CAMERAS || (int)bits.size() * 4 < tiles){
                continue;
            }
            for (int c = 0; c < tiles; c++){
                map.high.push_back((bits.mid(c / 4, 1).toInt(nullptr, 16) >> (3 - c % 4)) & 1);
            }
            ret.emplace(m.captured(1), std::move(map));
        }
        return ret;
    }();
    return MAPS;
}


}   //  namespace



QString tile_name(const Tile& tile){
    return QString("%1,%2").arg(tile.column).arg(tile.row);
}

bool BattleMap::has(const Tile& tile) const{
    return tile.column >= 1 && tile.column <= columns && tile.row >= 1 && tile.row <= rows;
}
std::optional<bool> BattleMap::is_high(const Tile& tile) const{
    if (!has(tile) || high.size() != (size_t)columns * rows){
        return std::nullopt;
    }
    return high[(size_t)(tile.row - 1) * columns + tile.column - 1];
}
QString BattleMap::text() const{
    return QString("map %1x%2 camera %3").arg(columns).arg(rows).arg(camera);
}

std::optional<BattleMap> map_of_stage(const QString& stage){
    const auto iter = all_maps().find(stage.trimmed().toUpper());
    if (iter == all_maps().end()){
        return std::nullopt;
    }
    return iter->second;
}
int stages_with_a_map(){
    return (int)all_maps().size();
}


QPoint tile_place(const BattleMap& map, const Tile& tile, bool high, Look look, const QSize& screen){
    return tile_point(map, tile, high, look, screen).toPoint();
}
QPolygonF tile_edge(const BattleMap& map, const Tile& tile, bool high, Look look, const QSize& screen){
    QPolygonF ret;
    for (const auto& [right, down] : {std::pair(-0.5, -0.5), std::pair(0.5, -0.5), std::pair(0.5, 0.5), std::pair(-0.5, 0.5)}){
        ret << tile_point(map, tile, high, look, screen, right, down);
    }
    return ret;
}
QPoint skill_button(const BattleMap& map, const Tile& tile, const QSize& screen){
    return button_beside(map, tile, 1, screen);
}
QPoint retreat_button(const BattleMap& map, const Tile& tile, const QSize& screen){
    return button_beside(map, tile, -1, screen);
}

std::optional<double> lit_part(const QImage& picture, const BattleMap& map, const Tile& tile, bool high){
    const Lit lit = look_at_tile(picture, map, tile, high);
    if (lit.seen < ACROSS * ACROSS / 4){
        return std::nullopt;
    }
    return lit.part;
}


std::optional<BattleMap> find_map(const std::vector<QImage>& pictures){
    struct Fit{
        double score = 0;
        BattleMap map;
    };
    std::vector<Fit> fits;
    for (int camera = 1; camera <= CAMERAS; camera++){
        for (const int columns : {14, 15}){
            for (const int rows : {10, 11}){
                BattleMap map;
                map.columns = columns;
                map.rows = rows;
                map.camera = camera;
                double all = 0;
                double all_squares = 0;
                for (const QImage& picture : pictures){
                    if (picture.width() < 200 || picture.height() < 200){
                        continue;
                    }
                    //  (The green tiles of one operator are all on the ground, or nearly all high.)
                    double its = 0;
                    double its_squares = 0;
                    for (const bool high : {false, true}){
                        double sum = 0;
                        double squares = 0;
                        for (int column = 1; column <= columns; column++){
                            for (int row = 1; row <= rows; row++){
                                const Lit lit = look_at_tile(picture, map, Tile{column, row}, high);
                                if (lit.seen < ACROSS * ACROSS * 3 / 4){
                                    continue;
                                }
                                sum += lit.part;
                                squares += lit.part * lit.part;
                            }
                        }
                        if (sum >= 4 && squares * its >= its_squares * sum){
                            its = sum;
                            its_squares = squares;
                        }
                    }
                    all += its;
                    all_squares += its_squares;
                }
                //  1 when every tile is green as a whole or not at all.
                const double score = all > 0 ? all_squares / all : 0;
                fits.push_back(Fit{score, std::move(map)});
            }
        }
    }
    std::stable_sort(fits.begin(), fits.end(), [](const Fit& a, const Fit& b){ return a.score > b.score; });
    const Fit best = fits.front();
    if (best.score < 0.75){
        return std::nullopt;
    }
    //  Cameras 1 and 2 are half a tile apart: with one row more the same tiles are in the same places. Of 483 stages one has
    //  camera 1, so it is taken for 2 then.
    const QSize size = pictures.front().size();
    const auto same_places = [&](const BattleMap& a, const BattleMap& b){
        const QPoint middle = tile_place(a, Tile{a.columns / 2, a.rows / 2}, false, Look::CARD, size);
        for (int column = 1; column <= b.columns; column++){
            for (int row = 1; row <= b.rows; row++){
                const QPoint away = tile_place(b, Tile{column, row}, false, Look::CARD, size) - middle;
                if (std::hypot(away.x(), away.y()) < 0.01 * size.height()){
                    return true;
                }
            }
        }
        return false;
    };
    BattleMap ret = best.map;
    for (const Fit& other : fits){
        if (other.map == best.map){
            continue;
        }
        if (best.score - other.score >= 0.03){
            break;
        }
        const bool two = best.map.camera + other.map.camera == 3;
        if (!two || !same_places(best.map, other.map)){
            return std::nullopt;
        }
        if (other.map.camera == 2){
            ret = other.map;
        }
    }
    return ret;
}


QImage draw_tiles(const QImage& picture, const BattleMap& map, Look look){
    QImage ret = picture.convertToFormat(QImage::Format_RGB32);
    QPainter painter(&ret);
    painter.setRenderHint(QPainter::Antialiasing);
    QFont font = painter.font();
    font.setPixelSize(std::max(10, picture.height() / 45));
    font.setBold(true);
    painter.setFont(font);
    for (int column = 1; column <= map.columns; column++){
        for (int row = 1; row <= map.rows; row++){
            const Tile tile{column, row};
            const bool high = map.is_high(tile).value_or(false);
            const QPolygonF edge = tile_edge(map, tile, high, look, picture.size());
            const QRectF around = edge.boundingRect();
            if (!around.intersects(QRectF(ret.rect()))){
                continue;
            }
            painter.setPen(QPen(high ? QColor(255, 190, 60) : QColor(90, 220, 255), 2));
            painter.setBrush(Qt::NoBrush);
            painter.drawPolygon(edge);
            const QRect place(tile_place(map, tile, high, look, picture.size()) - QPoint(60, 20), QSize(120, 40));
            painter.setPen(QColor(0, 0, 0));
            painter.drawText(place.translated(1, 1), Qt::AlignCenter, tile_name(tile));
            painter.setPen(QColor(255, 255, 255));
            painter.drawText(place, Qt::AlignCenter, tile_name(tile));
        }
    }
    return ret;
}


}
}
}
