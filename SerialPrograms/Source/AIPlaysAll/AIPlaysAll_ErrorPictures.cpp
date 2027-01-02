/*  AIPlaysAll Error Pictures
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <QColor>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include "AIPlaysAll_ErrorPictures.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{


//  The field that everything below is drawn on.
constexpr double FIELD_W = 320;
constexpr double FIELD_H = 200;

const QColor PAPER_TOP(0x26, 0x30, 0x45);
const QColor PAPER_LOW(0x1b, 0x22, 0x32);
const QColor EDGE(0xd5, 0xde, 0xec);            //  the lines of a thing
const QColor BODY(0x3a, 0x46, 0x5f);            //  what it is made of
const QColor BODY_DARK(0x12, 0x17, 0x23);
const QColor GLASS(0x2f, 0x6f, 0xd8);           //  a screen that is on
const QColor GLASS_LIGHT(0x6b, 0xa5, 0xff);
const QColor BOARD_GREEN(0x1f, 0x7a, 0x55);
const QColor GOLD(0xf0, 0xc3, 0x54);
const QColor GOOD(0x5c, 0xc9, 0x8a);
const QColor BAD(0xef, 0x5f, 0x5f);
const QColor NOTE(0xff, 0xd7, 0x4a);            //  look here
const QColor QUIET(0x8a, 0x97, 0xad);


class Sketch{
public:
    explicit Sketch(QPainter& painter)
        : p(painter)
    {}

    //  ---- Lines and shapes

    void pen(const QColor& color, double width){
        p.setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    }
    void box(const QRectF& r, double radius, const QColor& fill, const QColor& ring = EDGE, double width = 2.4){
        if (ring.isValid()){
            pen(ring, width);
        }else{
            p.setPen(Qt::NoPen);
        }
        p.setBrush(fill.isValid() ? QBrush(fill) : QBrush(Qt::NoBrush));
        p.drawRoundedRect(r, radius, radius);
    }
    void disc(double x, double y, double radius, const QColor& fill, const QColor& ring = QColor(), double width = 2.4){
        box(QRectF(x - radius, y - radius, 2 * radius, 2 * radius), radius, fill, ring, width);
    }
    void line(std::initializer_list<QPointF> points, const QColor& color, double width = 2.4){
        pen(color, width);
        p.setBrush(Qt::NoBrush);
        p.drawPolyline(QPolygonF(QList<QPointF>(points)));
    }
    void shape(std::initializer_list<QPointF> points, const QColor& fill, const QColor& ring = QColor(), double width = 2.4){
        if (ring.isValid()){
            pen(ring, width);
        }else{
            p.setPen(Qt::NoPen);
        }
        p.setBrush(fill);
        p.drawPolygon(QPolygonF(QList<QPointF>(points)));
    }
    void arrow(const QPointF& from, const QPointF& to, const QColor& color = NOTE, double width = 5){
        const QPointF way = to - from;
        const double length = std::max(1.0, std::hypot(way.x(), way.y()));
        const QPointF one = way / length;
        const QPointF side(-one.y(), one.x());
        const double head = width * 2.6;
        line({from, to - one * head * 0.7}, color, width);
        shape({to, to - one * head + side * head * 0.62, to - one * head - side * head * 0.62}, color, color, 1.5);
    }

    //  ---- Marks

    void cross(double x, double y, double radius = 15){
        disc(x, y, radius, BAD, PAPER_LOW, 3);
        const double a = radius * 0.38;
        line({{x - a, y - a}, {x + a, y + a}}, Qt::white, radius * 0.24);
        line({{x - a, y + a}, {x + a, y - a}}, Qt::white, radius * 0.24);
    }
    void tick(double x, double y, double radius = 15){
        disc(x, y, radius, GOOD, PAPER_LOW, 3);
        line({{x - radius * 0.42, y + radius * 0.04}, {x - radius * 0.1, y + radius * 0.36}, {x + radius * 0.45, y - radius * 0.32}}, Qt::white, radius * 0.24);
    }
    void attention(double x, double y, double size = 17){
        shape({{x, y - size}, {x + size * 1.08, y + size * 0.82}, {x - size * 1.08, y + size * 0.82}}, NOTE, NOTE, 4);
        line({{x, y - size * 0.42}, {x, y + size * 0.18}}, BODY_DARK, size * 0.2);
        disc(x, y + size * 0.52, size * 0.12, BODY_DARK);
    }
    //  "on": a setting that has to be on, or off.
    void toggle(double x, double y, bool on, double h = 30){
        box(QRectF(x - h * 0.9, y - h / 2, h * 1.8, h), h / 2, on ? GOOD : QUIET, QColor());
        disc(x + (on ? 1 : -1) * h * 0.4, y, h * 0.38, Qt::white);
    }
    void waves(double x, double y, double size, const QColor& color, int count = 3){
        disc(x, y, size * 0.09, color);
        for (int c = 1; c <= count; c++){
            const double radius = size * c / count;
            pen(color, size * 0.11);
            p.setBrush(Qt::NoBrush);
            p.drawArc(QRectF(x - radius, y - radius, 2 * radius, 2 * radius), 45 * 16, 90 * 16);
        }
    }
    //  A part of a circle with an arrow at its end: again, or together.
    void again(double x, double y, double radius, const QColor& color, double width = 5){
        pen(color, width);
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(x - radius, y - radius, 2 * radius, 2 * radius), 30 * 16, 290 * 16);
        const double a = 30 * 3.14159265358979 / 180;
        const QPointF end(x + radius * std::cos(a), y - radius * std::sin(a));
        shape({end + QPointF(-width * 1.7, -width * 0.9), end + QPointF(width * 1.5, -width * 1.5), end + QPointF(width * 0.9, width * 1.6)}, color, color, 1.5);
    }

    //  ---- Things

    void computer(double x, double y, double size = 1.0, bool on = true){
        const double w = 82 * size;
        const double h = 54 * size;
        box(QRectF(x - w / 2, y - h / 2 - 6 * size, w, h), 6 * size, BODY_DARK);
        box(QRectF(x - w / 2 + 6 * size, y - h / 2, w - 12 * size, h - 12 * size), 2 * size, on ? GLASS : BODY_DARK, QColor());
        if (on){
            shape({
                {x - w / 2 + 6 * size, y - h / 2}, {x - 6 * size, y - h / 2},
                {x - 24 * size, y + h / 2 - 12 * size}, {x - w / 2 + 6 * size, y + h / 2 - 12 * size},
            }, GLASS_LIGHT);
        }
        box(QRectF(x - 7 * size, y + h / 2 - 6 * size, 14 * size, 9 * size), 1, EDGE, QColor());
        box(QRectF(x - 22 * size, y + h / 2 + 2 * size, 44 * size, 5 * size), 2.5 * size, EDGE, QColor());
    }
    //  A window on a screen; returns what is inside it.
    QRectF window(const QRectF& r, const QColor& bar = GLASS){
        box(r, 7, BODY_DARK);
        QPainterPath top;
        top.addRoundedRect(QRectF(r.left() + 2, r.top() + 2, r.width() - 4, 22), 5, 5);
        p.setPen(Qt::NoPen);
        p.setBrush(bar);
        p.drawPath(top);
        for (int c = 0; c < 3; c++){
            disc(r.right() - 12 - c * 11, r.top() + 12, 3, Qt::white);
        }
        return r.adjusted(8, 30, -8, -8);
    }
    //  "apart": how far its two controllers stand from it.
    void console(double x, double y, double size = 1.0, bool on = true, double apart = 0){
        const double w = 74 * size;
        const double h = 52 * size;
        box(QRectF(x - w / 2, y - h / 2, w, h), 3 * size, BODY_DARK);
        box(QRectF(x - w / 2 + 5 * size, y - h / 2 + 5 * size, w - 10 * size, h - 10 * size), 2 * size, on ? GLASS : QColor(0x05, 0x07, 0x0b), QColor());
        if (on){
            shape({
                {x - w / 2 + 5 * size, y - h / 2 + 5 * size}, {x + 2 * size, y - h / 2 + 5 * size},
                {x - 16 * size, y + h / 2 - 5 * size}, {x - w / 2 + 5 * size, y + h / 2 - 5 * size},
            }, GLASS_LIGHT);
        }
        for (int side : {-1, 1}){
            const double cx = x + side * (w / 2 + 9 * size + apart);
            const QColor color = side < 0 ? QColor(0x3f, 0xb8, 0xb0) : QColor(0xe8, 0x87, 0x5b);
            box(QRectF(cx - 9 * size, y - h / 2, 18 * size, h), 8 * size, color);
            disc(cx, y + (side < 0 ? -11 : 9) * size, 4.6 * size, BODY_DARK);
            for (int c = 0; c < 4; c++){
                const double a = c * 1.5707963;
                disc(cx + 4.4 * size * std::cos(a), y + (side < 0 ? 9 : -11) * size + 4.4 * size * std::sin(a), 1.7 * size, BODY_DARK);
            }
        }
    }
    void dock(double x, double y, double size = 1.0, bool on = true){
        const double w = 92 * size;
        box(QRectF(x - 32 * size, y - 40 * size, 64 * size, 30 * size), 3 * size, on ? GLASS : QColor(0x05, 0x07, 0x0b));
        box(QRectF(x - w / 2, y - 22 * size, w, 50 * size), 6 * size, BODY);
        disc(x + w / 2 - 12 * size, y + 16 * size, 3.2 * size, on ? GOOD : QUIET);
    }
    void board(double x, double y, double size = 1.0, bool on = true){
        const double w = 62 * size;
        const double h = 36 * size;
        box(QRectF(x - w / 2, y - h / 2, w, h), 4 * size, BOARD_GREEN);
        box(QRectF(x - 15 * size, y - 11 * size, 24 * size, 22 * size), 2 * size, BODY_DARK, QColor());
        for (int c = 0; c < 7; c++){
            const double px = x - w / 2 + (7 + c * 8) * size;
            disc(px, y - h / 2 + 4 * size, 1.6 * size, GOLD);
            disc(px, y + h / 2 - 4 * size, 1.6 * size, GOLD);
        }
        disc(x + 20 * size, y - 5 * size, 3.2 * size, on ? GOOD : BAD);
        box(QRectF(x + 15.5 * size, y + 2 * size, 9 * size, 7 * size), 1.5 * size, QColor(0xe6, 0xeb, 0xf3), QColor());
    }
    void capture_card(double x, double y, double size = 1.0, bool on = true){
        box(QRectF(x - 30 * size, y - 17 * size, 60 * size, 34 * size), 8 * size, BODY);
        box(QRectF(x - 19 * size, y - 3 * size, 38 * size, 5 * size), 2.5 * size, on ? GOOD : QUIET, QColor());
    }
    void phone(double x, double y, double size = 1.0, bool on = true){
        box(QRectF(x - 30 * size, y - 56 * size, 60 * size, 112 * size), 10 * size, BODY_DARK);
        box(QRectF(x - 25 * size, y - 47 * size, 50 * size, 92 * size), 4 * size, on ? QColor(0x24, 0x4a, 0x86) : QColor(0x05, 0x07, 0x0b), QColor());
        disc(x, y - 51.5 * size, 1.8 * size, EDGE);
    }
    void television(const QRectF& r){
        box(r, 6, BODY_DARK);
        line({{r.center().x() - 34, r.bottom() + 12}, {r.center().x() - 22, r.bottom()}}, EDGE, 4);
        line({{r.center().x() + 34, r.bottom() + 12}, {r.center().x() + 22, r.bottom()}}, EDGE, 4);
    }
    //  A cable of which the ends are plugged in; "broken": it is out in the middle.
    void cable(const QPointF& from, const QPointF& to, bool broken, double sag = 0){
        const QPointF middle = (from + to) / 2 + QPointF(0, sag);
        if (!broken){
            QPainterPath path(from);
            path.quadTo(middle + QPointF(0, sag), to);
            pen(EDGE, 5);
            p.setBrush(Qt::NoBrush);
            p.drawPath(path);
            return;
        }
        const double side = to.x() >= from.x() ? 1 : -1;
        const QPointF left = middle - QPointF(side * 20, 0);
        const QPointF right = middle + QPointF(side * 20, 0);
        line({from, left}, EDGE, 5);
        line({right, to}, EDGE, 5);
        box(QRectF(left.x() - 7, left.y() - 7, 14, 14), 3, EDGE, QColor());
        box(QRectF(right.x() - 7, right.y() - 7, 14, 14), 3, EDGE, QColor());
        line({left + QPointF(side * 7, -3), left + QPointF(side * 12, -3)}, GOLD, 2.4);
        line({left + QPointF(side * 7, 3), left + QPointF(side * 12, 3)}, GOLD, 2.4);
        cross(middle.x(), middle.y() - 26, 14);
    }
    //  A gamepad.
    void pad(double x, double y, double size, const QColor& color){
        QPainterPath path;
        path.moveTo(x - 30 * size, y - 16 * size);
        path.cubicTo(x - 12 * size, y - 22 * size, x + 12 * size, y - 22 * size, x + 30 * size, y - 16 * size);
        path.cubicTo(x + 44 * size, y - 4 * size, x + 48 * size, y + 26 * size, x + 36 * size, y + 26 * size);
        path.cubicTo(x + 28 * size, y + 26 * size, x + 24 * size, y + 12 * size, x + 16 * size, y + 11 * size);
        path.lineTo(x - 16 * size, y + 11 * size);
        path.cubicTo(x - 24 * size, y + 12 * size, x - 28 * size, y + 26 * size, x - 36 * size, y + 26 * size);
        path.cubicTo(x - 48 * size, y + 26 * size, x - 44 * size, y - 4 * size, x - 30 * size, y - 16 * size);
        pen(EDGE, 2.4);
        p.setBrush(color);
        p.drawPath(path);
        line({{x - 29 * size, y - 3 * size}, {x - 17 * size, y - 3 * size}}, EDGE, 4 * size);
        line({{x - 23 * size, y - 9 * size}, {x - 23 * size, y + 3 * size}}, EDGE, 4 * size);
        disc(x + 18 * size, y - 3 * size, 3.2 * size, GOLD);
        disc(x + 28 * size, y - 3 * size, 3.2 * size, GOLD);
        disc(x + 23 * size, y - 8.5 * size, 3.2 * size, GOLD);
        disc(x + 23 * size, y + 2.5 * size, 3.2 * size, GOLD);
    }
    void gear(double x, double y, double radius, const QColor& color){
        pen(color, radius * 0.42);
        for (int c = 0; c < 8; c++){
            const double a = c * 0.78539816;
            p.drawLine(QPointF(x + radius * 0.8 * std::cos(a), y + radius * 0.8 * std::sin(a)), QPointF(x + radius * 1.08 * std::cos(a), y + radius * 1.08 * std::sin(a)));
        }
        disc(x, y, radius * 0.82, color);
        disc(x, y, radius * 0.36, PAPER_LOW);
    }
    void person(double x, double y, double size, const QColor& color){
        disc(x, y - 16 * size, 11 * size, color, EDGE);
        QPainterPath path;
        path.moveTo(x - 18 * size, y + 24 * size);
        path.cubicTo(x - 20 * size, y - 6 * size, x + 20 * size, y - 6 * size, x + 18 * size, y + 24 * size);
        path.closeSubpath();
        pen(EDGE, 2.4);
        p.setBrush(color);
        p.drawPath(path);
    }
    void heart(double x, double y, double size, const QColor& color, const QColor& ring = EDGE){
        QPainterPath path;
        path.moveTo(x, y + 20 * size);
        path.cubicTo(x - 34 * size, y - 2 * size, x - 20 * size, y - 26 * size, x, y - 9 * size);
        path.cubicTo(x + 20 * size, y - 26 * size, x + 34 * size, y - 2 * size, x, y + 20 * size);
        pen(ring, 2.4);
        p.setBrush(color);
        p.drawPath(path);
    }
    void globe(double x, double y, double radius, const QColor& color){
        disc(x, y, radius, BODY_DARK, color, 4);
        pen(color, 3);
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(x, y), radius * 0.45, radius);
        p.drawLine(QPointF(x - radius, y), QPointF(x + radius, y));
        p.drawLine(QPointF(x - radius * 0.86, y - radius * 0.5), QPointF(x + radius * 0.86, y - radius * 0.5));
        p.drawLine(QPointF(x - radius * 0.86, y + radius * 0.5), QPointF(x + radius * 0.86, y + radius * 0.5));
    }
    //  Lines where words would be.
    void words(double x, double y, double w, int count, double pitch = 11, const QColor& color = QUIET){
        for (int c = 0; c < count; c++){
            line({{x, y + c * pitch}, {x + w * (c % 2 == 0 ? 1.0 : 0.7), y + c * pitch}}, color, 4);
        }
    }
    //  A flat view of a game from above: grass and a path.
    void field(const QRectF& r){
        box(r, 6, QColor(0x2f, 0x7d, 0x4f));
        p.save();
        p.setClipRect(r.adjusted(2, 2, -2, -2), Qt::IntersectClip);
        box(QRectF(r.left(), r.center().y() - 20, r.width(), 40), 0, QColor(0xd9, 0xc0, 0x8c), QColor());
        for (int c = 0; c < 14; c++){
            const double x = r.left() + 14 + (c * 47) % (int)(r.width() - 20);
            const double y = (c % 2 == 0 ? r.top() + 14 + (c * 7) % 18 : r.bottom() - 14 - (c * 5) % 18);
            line({{x - 4, y}, {x - 2, y - 7}}, QColor(0x58, 0xb0, 0x74), 2);
            line({{x + 1, y}, {x + 2, y - 8}}, QColor(0x58, 0xb0, 0x74), 2);
        }
        p.restore();
    }

    QPainter& p;
};


void draw_field(Sketch& s, HelpPicture picture){
    QPainter& p = s.p;
    switch (picture){
    case HelpPicture::CARD_CABLE:
        s.capture_card(86, 104, 1.45, false);
        s.computer(248, 96, 1.2);
        s.cable({132, 110}, {196, 110}, true);
        break;
    case HelpPicture::CARD_TAKEN:
        s.window(QRectF(24, 26, 104, 70));
        s.window(QRectF(192, 26, 104, 70), QColor(0xe8, 0x87, 0x5b));
        s.capture_card(160, 158, 1.3);
        s.arrow({76, 104}, {116, 142}, EDGE, 4);
        s.arrow({244, 104}, {204, 142}, EDGE, 4);
        s.cross(244, 74, 17);
        s.tick(76, 74, 17);
        break;
    case HelpPicture::NO_PICTURE:
        s.cable({82, 112}, {142, 112}, false);
        s.cable({184, 112}, {238, 112}, false);
        s.dock(54, 104, 0.82);
        s.capture_card(162, 112, 1.0);
        s.computer(266, 104, 0.95, false);
        s.disc(112, 112, 17, QColor(), NOTE, 4);
        s.disc(211, 112, 17, QColor(), NOTE, 4);
        s.arrow({112, 58}, {112, 88});
        s.arrow({211, 58}, {211, 88});
        break;
    case HelpPicture::BLACK_PICTURE:
        s.cable({130, 120}, {196, 120}, false);
        s.dock(88, 106, 1.15, false);
        s.capture_card(228, 120, 1.25, false);
        s.disc(163, 120, 19, QColor(), NOTE, 4);
        s.arrow({163, 64}, {163, 94});
        //  The moon: it sleeps.
        {
            QPainterPath moon;
            moon.addEllipse(QPointF(88, 34), 17, 17);
            QPainterPath bite;
            bite.addEllipse(QPointF(97, 28), 15, 15);
            p.setPen(Qt::NoPen);
            p.setBrush(GOLD);
            p.drawPath(moon.subtracted(bite));
        }
        break;
    case HelpPicture::SCREEN_SIZE:{
        const QRectF tv(62, 22, 196, 124);
        s.television(tv);
        s.box(tv.adjusted(26, 20, -26, -20), 2, GLASS, QColor());
        s.arrow({110, 72}, {72, 34});
        s.arrow({210, 72}, {248, 34});
        s.arrow({110, 98}, {72, 134});
        s.arrow({210, 98}, {248, 134});
        break;
    }
    case HelpPicture::RESOLUTION:{
        const QRectF tv(52, 20, 216, 130);
        s.television(tv);
        p.setPen(QPen(NOTE, 3, Qt::DashLine, Qt::FlatCap));
        p.setBrush(Qt::NoBrush);
        p.drawRect(tv.adjusted(14, 14, -14, -14));
        s.box(QRectF(74, 78, 74, 48), 2, GLASS, QColor());
        s.arrow({154, 78}, {208, 46});
        break;
    }
    case HelpPicture::SOUND:
        s.shape({{72, 80}, {98, 80}, {134, 48}, {134, 152}, {98, 120}, {72, 120}}, BODY, EDGE);
        p.setBrush(Qt::NoBrush);
        for (int c = 0; c < 3; c++){
            s.pen(QUIET, 6);
            const double radius = 24 + c * 20;
            p.drawArc(QRectF(150 - radius, 100 - radius, 2 * radius, 2 * radius), -45 * 16, 90 * 16);
        }
        s.cross(236, 100, 26);
        break;
    case HelpPicture::PHONE_ALLOW:
        s.phone(128, 100, 1.55);
        s.box(QRectF(95, 58, 66, 88), 6, QColor(0xee, 0xf2, 0xf8), QColor());
        s.words(103, 70, 48, 2, 10);
        s.box(QRectF(103, 94, 13, 13), 2, GOOD, QColor());
        s.line({{106, 100}, {109, 104}, {114, 97}}, Qt::white, 2.4);
        s.line({{122, 101}, {151, 101}}, QUIET, 4);
        s.box(QRectF(111, 117, 42, 19), 9, GLASS, QColor());
        s.arrow({232, 126}, {162, 126});
        break;
    case HelpPicture::PHONE_CABLE:
        s.phone(76, 100, 1.1);
        s.computer(250, 96, 1.2);
        s.cable({112, 124}, {198, 124}, true);
        break;
    case HelpPicture::PHONE_SETTING:
        s.phone(118, 100, 1.55);
        for (int c = 0; c < 3; c++){
            const double y = 62 + c * 34;
            s.box(QRectF(84, y - 12, 68, 25), 4, QColor(0xee, 0xf2, 0xf8), QColor());
            s.line({{91, y}, {118, y}}, QUIET, 4);
            s.toggle(136, y, c != 2, 14);
        }
        s.disc(136, 96, 20, QColor(), NOTE, 4);
        s.arrow({236, 96}, {166, 96});
        break;
    case HelpPicture::PHONE_LOCK:
        s.phone(160, 100, 1.55, false);
        s.pen(EDGE, 6);
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(146, 64, 28, 36), 0, 180 * 16);
        s.line({{146, 82}, {146, 92}}, EDGE, 6);
        s.line({{174, 82}, {174, 92}}, EDGE, 6);
        s.box(QRectF(139, 92, 42, 34), 5, GOLD, QColor());
        s.disc(160, 106, 4, BODY_DARK);
        s.line({{160, 106}, {160, 115}}, BODY_DARK, 4);
        break;
    case HelpPicture::WIRED_SETTING:{
        //  The settings of a Switch, with the one that counts.
        const QRectF screen(34, 24, 252, 142);
        s.box(screen, 8, QColor(0xee, 0xf2, 0xf8));
        s.gear(54, 44, 9, QUIET);
        s.line({{72, 44}, {136, 44}}, QUIET, 5);
        s.line({{46, 60}, {274, 60}}, QColor(0xc9, 0xd1, 0xde), 2);
        for (int c = 0; c < 3; c++){
            const double y = 79 + c * 32;
            if (c == 1){
                s.box(QRectF(42, y - 15, 236, 31), 5, QColor(0xd9, 0xe7, 0xff), GLASS, 3);
                s.pad(62, y - 1, 0.28, GLASS);
            }
            s.line({{c == 1 ? 86.0 : 54.0, y}, {c == 1 ? 186.0 : 150.0, y}}, c == 1 ? BODY : QUIET, 5);
            if (c == 1){
                s.toggle(248, y, true, 20);
            }
        }
        s.arrow({248, 186}, {248, 130});
        break;
    }
    case HelpPicture::GRIP_ORDER:{
        const QRectF screen(28, 30, 164, 108);
        s.television(screen);
        s.box(screen.adjusted(8, 8, -8, -8), 3, QColor(0xee, 0xf2, 0xf8), QColor());
        for (int c = 0; c < 4; c++){
            s.box(QRectF(46 + c * 33, 66, 27, 34), 4, c == 0 ? QColor(0xd9, 0xe7, 0xff) : QColor(0xdd, 0xe3, 0xec), c == 0 ? GLASS : QColor(0xb9, 0xc3, 0xd3), 2.4);
            s.disc(54 + c * 33, 108, 2.4, c == 0 ? GOOD : QUIET);
        }
        s.pad(59.5, 82, 0.24, GLASS);
        s.board(262, 116, 1.1);
        s.waves(262, 88, 34, NOTE);
        s.arrow({222, 72}, {202, 82});
        break;
    }
    case HelpPicture::JOYCONS_OFF:
        s.console(160, 86, 1.25, true, 32);
        s.arrow({96, 142}, {50, 142});
        s.arrow({224, 142}, {270, 142});
        s.pad(160, 166, 0.55, BODY);
        s.cross(190, 152, 11);
        break;
    case HelpPicture::BOARD_COMPUTER:
        s.board(76, 108, 1.5, false);
        s.computer(252, 96, 1.2);
        s.cable({124, 112}, {200, 112}, true);
        break;
    case HelpPicture::BOARD_CONSOLE:
        s.board(72, 110, 1.4, true);
        s.dock(248, 104, 1.15);
        s.cable({117, 114}, {194, 114}, true);
        break;
    case HelpPicture::BOARD_RESET:
        s.board(152, 116, 3.0, false);
        s.arrow({212, 30}, {212, 112}, NOTE, 7);
        s.disc(212, 132, 23, QColor(), NOTE, 4);
        break;
    case HelpPicture::BOARD_TAKEN:
        s.window(QRectF(24, 26, 104, 70));
        s.window(QRectF(192, 26, 104, 70), QColor(0xe8, 0x87, 0x5b));
        s.board(160, 158, 1.25);
        s.arrow({76, 104}, {114, 142}, EDGE, 4);
        s.arrow({244, 104}, {206, 142}, EDGE, 4);
        s.cross(244, 74, 17);
        s.tick(76, 74, 17);
        break;
    case HelpPicture::CONTROLLER:
        s.pad(92, 92, 1.15, BODY);
        s.pad(228, 92, 1.15, GLASS);
        s.cross(92, 150, 17);
        s.tick(228, 150, 17);
        break;
    case HelpPicture::OPTIONS:{
        const QRectF in = s.window(QRectF(56, 22, 208, 152));
        for (int c = 0; c < 3; c++){
            const double y = in.top() + 18 + c * 36;
            s.line({{in.left() + 8, y}, {in.left() + 76, y}}, QUIET, 5);
            s.box(QRectF(in.left() + 92, y - 12, 92, 24), 5, c == 1 ? QColor(0xee, 0xf2, 0xf8) : BODY, c == 1 ? NOTE : QColor(), 3);
            s.line({{in.left() + 101, y}, {in.left() + 148, y}}, c == 1 ? BODY : QUIET, 4);
            s.shape({{in.left() + 164, y - 4}, {in.left() + 176, y - 4}, {in.left() + 170, y + 4}}, c == 1 ? BODY : QUIET);
        }
        s.arrow({304, 128}, {264, in.top() + 66});
        break;
    }
    case HelpPicture::HOME_MENU:{
        const QRectF screen(40, 24, 240, 142);
        s.box(screen, 8, QColor(0xee, 0xf2, 0xf8));
        s.disc(58, 42, 8, GOLD);
        const QColor tiles[4] = {GLASS, QColor(0xe8, 0x87, 0x5b), GOOD, QColor(0xb0, 0x7c, 0xe8)};
        for (int c = 0; c < 4; c++){
            s.box(QRectF(54 + c * 54, 62, 46, 46), 3, tiles[c], c == 0 ? NOTE : QColor(), 4);
        }
        for (int c = 0; c < 6; c++){
            s.disc(85 + c * 30, 132, 9, QColor(0xc9, 0xd1, 0xde));
        }
        s.attention(276, 158, 20);
        break;
    }
    case HelpPicture::EMULATOR:{
        const QRectF in = s.window(QRectF(30, 30, 164, 124));
        s.field(in);
        s.person(in.center().x(), in.center().y() - 2, 0.62, GLASS);
        s.console(254, 108, 0.66);
        s.arrow({204, 72}, {236, 72}, EDGE, 4);
        s.arrow({236, 54}, {204, 54}, EDGE, 4);
        break;
    }
    case HelpPicture::CLOCK:
        s.disc(118, 98, 58, QColor(0xee, 0xf2, 0xf8), EDGE, 5);
        for (int c = 0; c < 12; c++){
            const double a = c * 0.52359878;
            s.line({{118 + 48 * std::cos(a), 98 + 48 * std::sin(a)}, {118 + 52 * std::cos(a), 98 + 52 * std::sin(a)}}, QUIET, 3);
        }
        s.line({{118, 98}, {118, 62}}, BODY_DARK, 6);
        s.line({{118, 98}, {144, 112}}, BODY_DARK, 6);
        s.globe(238, 70, 26, QUIET);
        s.toggle(238, 134, false, 34);
        break;
    case HelpPicture::DS3_LIGHT:
        //  Open, with its two screens; the light in the hinge flashes.
        s.box(QRectF(62, 20, 148, 80), 8, BODY);
        s.box(QRectF(82, 30, 108, 60), 2, QColor(0x05, 0x07, 0x0b), QColor());
        s.box(QRectF(62, 106, 148, 74), 8, BODY);
        s.box(QRectF(98, 114, 76, 54), 2, QColor(0x05, 0x07, 0x0b), QColor());
        s.disc(80, 132, 8, EDGE);
        s.disc(192, 132, 7, NOTE);
        s.line({{190, 129}, {190, 135}}, BODY_DARK, 2);
        s.disc(204, 103, 7, QColor(0xff, 0xd7, 0x4a));
        s.disc(204, 103, 3.4, QColor(0xc6, 0x6b, 0xff));
        for (int c = 0; c < 5; c++){
            const double a = -1.1 + c * 0.55;
            s.line({
                {204 + 13 * std::cos(a), 103 + 13 * std::sin(a)}, {204 + 23 * std::cos(a), 103 + 23 * std::sin(a)}
            }, c % 2 == 0 ? QColor(0xff, 0xd7, 0x4a) : QColor(0xc6, 0x6b, 0xff), 4);
        }
        s.again(268, 103, 24, NOTE);
        break;
    case HelpPicture::NETWORK:
        s.computer(66, 118, 1.0);
        s.console(250, 126, 0.95);
        s.waves(158, 92, 52, QUIET);
        s.cross(158, 122, 17);
        break;
    case HelpPicture::INTERNET:
        s.computer(88, 108, 1.25);
        s.globe(238, 100, 42, GLASS_LIGHT);
        s.cross(168, 100, 17);
        break;
    case HelpPicture::DISK:
        s.box(QRectF(66, 52, 188, 96), 12, BODY);
        s.box(QRectF(84, 74, 152, 22), 6, BODY_DARK, QColor());
        s.box(QRectF(87, 77, 146, 16), 4, BAD, QColor());
        s.disc(232, 126, 5, BAD);
        s.words(88, 122, 84, 2, 11);
        break;
    case HelpPicture::AI_KEY:
        s.pen(GOLD, 11);
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(98, 100), 27, 27);
        s.line({{126, 100}, {238, 100}}, GOLD, 11);
        s.line({{206, 100}, {206, 128}}, GOLD, 11);
        s.line({{234, 100}, {234, 122}}, GOLD, 11);
        s.cross(244, 58, 18);
        break;
    case HelpPicture::TEAM:
        s.heart(88, 104, 1.7, BODY, QUIET);
        s.cross(118, 134, 14);
        s.arrow({140, 102}, {184, 102});
        s.heart(238, 100, 1.9, BAD);
        s.line({{238, 90}, {238, 112}}, Qt::white, 6);
        s.line({{227, 101}, {249, 101}}, Qt::white, 6);
        break;
    case HelpPicture::BAG:{
        QPainterPath bag;
        bag.addRoundedRect(QRectF(66, 72, 92, 84), 18, 18);
        s.pen(EDGE, 2.4);
        p.setBrush(QColor(0xb5, 0x6b, 0x43));
        p.drawPath(bag);
        s.pen(EDGE, 5);
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(90, 46, 44, 52), 0, 180 * 16);
        s.box(QRectF(82, 108, 60, 36), 8, QColor(0x8e, 0x4f, 0x2f));
        s.cross(152, 78, 15);
        s.arrow({226, 92}, {178, 92});
        s.disc(254, 92, 16, GOLD, EDGE);
        s.disc(254, 92, 8, QColor(), QColor(0xb5, 0x85, 0x1e), 3);
        break;
    }
    case HelpPicture::BOX:
        for (int row = 0; row < 3; row++){
            for (int c = 0; c < 5; c++){
                const bool open = row == 1 && c == 3;
                const QRectF cell(62 + c * 41, 38 + row * 43, 34, 36);
                s.box(cell, 6, open ? BODY_DARK : BODY, open ? NOTE : QUIET, open ? 3.4 : 2);
                if (!open){
                    s.heart(cell.center().x(), cell.center().y() + 1, 0.42, row == 0 ? GLASS_LIGHT : row == 1 ? GOOD : QColor(0xe8, 0x87, 0x5b), QColor(0, 0, 0, 0));
                }
            }
        }
        s.arrow({202, 99}, {202, 16}, NOTE, 5);
        break;
    case HelpPicture::SAVE:
        s.person(74, 108, 1.5, GLASS);
        s.person(240, 108, 1.5, BODY);
        s.box(QRectF(96, 122, 40, 40), 4, GOLD);
        s.box(QRectF(105, 122, 22, 13), 1, BODY_DARK, QColor());
        s.box(QRectF(103, 142, 26, 20), 1, QColor(0xee, 0xf2, 0xf8), QColor());
        s.arrow({136, 84}, {186, 84});
        s.tick(268, 142, 15);
        break;
    case HelpPicture::LANGUAGE:{
        const auto bubble = [&](const QRectF& r, const QColor& color, double tail){
            s.shape({{tail - 9, r.bottom() - 4}, {tail + 9, r.bottom() - 4}, {tail - 4, r.bottom() + 17}}, color);
            s.box(r, 14, color, QColor());
        };
        bubble(QRectF(42, 40, 112, 76), GLASS, 76);
        bubble(QRectF(172, 76, 106, 72), QColor(0xee, 0xf2, 0xf8), 240);
        //  An A, and a letter of another alphabet.
        s.line({{80, 98}, {98, 56}, {116, 98}}, Qt::white, 7);
        s.line({{87, 84}, {109, 84}}, Qt::white, 7);
        s.line({{202, 98}, {248, 98}}, BODY, 6);
        s.line({{225, 88}, {225, 98}}, BODY, 6);
        s.line({{238, 98}, {206, 134}}, BODY, 6);
        s.line({{212, 104}, {246, 134}}, BODY, 6);
        break;
    }
    case HelpPicture::IN_THE_WAY:{
        const QRectF r(34, 26, 252, 140);
        s.field(r);
        s.person(92, 94, 0.95, GLASS);
        s.arrow({120, 96}, {164, 96});
        s.person(206, 94, 0.95, QColor(0xe8, 0x87, 0x5b));
        s.cross(206, 46, 15);
        break;
    }
    case HelpPicture::GAME:{
        const QRectF r(34, 26, 252, 140);
        s.field(r);
        s.person(96, 94, 0.95, GLASS);
        const QRectF menu(172, 40, 96, 112);
        s.box(menu, 7, QColor(0xee, 0xf2, 0xf8), BODY_DARK, 4);
        for (int c = 0; c < 4; c++){
            s.line({{192, 62 + c * 23.0}, {c % 2 == 0 ? 248.0 : 234.0, 62 + c * 23.0}}, QUIET, 5);
        }
        s.shape({{179, 56}, {187, 62}, {179, 68}}, BODY_DARK);
        s.cross(268, 42, 16);
        break;
    }
    case HelpPicture::GRAPHICS_CARD:
        s.box(QRectF(52, 60, 206, 82), 8, BODY);
        s.box(QRectF(88, 142, 96, 11), 2, GOLD, QColor());
        s.line({{44, 48}, {44, 164}}, EDGE, 6);
        for (double x : {104.0, 200.0}){
            s.disc(x, 101, 31, BODY_DARK, QUIET);
            for (int c = 0; c < 6; c++){
                const double a = c * 1.04719755;
                s.line({{x + 6 * std::cos(a), 101 + 6 * std::sin(a)}, {x + 25 * std::cos(a + 0.45), 101 + 25 * std::sin(a + 0.45)}}, QUIET, 6);
            }
            s.disc(x, 101, 7, EDGE);
        }
        s.attention(262, 62, 21);
        break;
    case HelpPicture::PROGRAM:
    default:{
        const QRectF in = s.window(QRectF(56, 24, 208, 148));
        s.gear(in.center().x() - 32, in.center().y() + 2, 34, QUIET);
        s.again(in.center().x() + 52, in.center().y() + 2, 26, NOTE, 6);
        break;
    }
    }
}


}   //  namespace


void draw_help_picture(QPainter& painter, const QRectF& r, HelpPicture picture){
    const double scale = std::min(r.width() / FIELD_W, r.height() / FIELD_H);
    if (scale <= 0){
        return;
    }
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.translate(r.center().x() - FIELD_W * scale / 2, r.center().y() - FIELD_H * scale / 2);
    painter.scale(scale, scale);
    QPainterPath paper;
    paper.addRoundedRect(QRectF(0, 0, FIELD_W, FIELD_H), 14, 14);
    QLinearGradient shade(0, 0, 0, FIELD_H);
    shade.setColorAt(0, PAPER_TOP);
    shade.setColorAt(1, PAPER_LOW);
    painter.fillPath(paper, shade);
    painter.setClipPath(paper, Qt::IntersectClip);
    Sketch sketch(painter);
    draw_field(sketch, picture);
    painter.restore();
}


}
}
