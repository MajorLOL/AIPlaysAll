/*  AIPlaysAll AI Plays: the card of a game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <QFont>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QStringList>
#include "ClaudePlays_GameCard.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


namespace{

constexpr int WIDTH = 256;
constexpr int HEIGHT = 128;
//  Room for the text inside the card.
constexpr int MARGIN = 14;
constexpr int MAX_LINES = 3;

//  The name in lines no wider than the card (as far as the words allow).
QStringList break_into_lines(const QString& name, const QFontMetrics& metrics, int width){
    QStringList lines;
    QString line;
    for (const QString& word : name.split(' ', Qt::SkipEmptyParts)){
        const QString attempt = line.isEmpty() ? word : line + ' ' + word;
        if (line.isEmpty() || metrics.horizontalAdvance(attempt) <= width){
            line = attempt;
        }else{
            lines.append(line);
            line = word;
        }
    }
    if (!line.isEmpty()){
        lines.append(line);
    }
    return lines;
}

}


namespace{

//  The name on the card, in the part of it from "left" on.
void draw_name(QPainter& painter, const std::string& name, int left);

}

QImage make_game_card(const std::string& name, QRgb ground){
    QImage image(WIDTH, HEIGHT, QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor::fromRgb(ground));
    painter.drawRoundedRect(QRectF(0, 0, WIDTH, HEIGHT), 16, 16);
    draw_name(painter, name, 0);
    return image;
}

QImage make_handheld_card(const std::string& name, QRgb ground){
    QImage image(WIDTH, HEIGHT, QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor::fromRgb(ground));
    painter.drawRoundedRect(QRectF(0, 0, WIDTH, HEIGHT), 16, 16);

    painter.save();
    painter.translate(66, 64);
    painter.rotate(-8);
    //  The body, with its shadow.
    painter.setBrush(QColor(0, 0, 0, 60));
    painter.drawRoundedRect(QRectF(-31, -49, 68, 108), 9, 9);
    painter.setBrush(QColor(0xf0, 0xec, 0xe2));
    painter.drawRoundedRect(QRectF(-34, -54, 68, 108), 9, 9);
    //  The screen in its dark frame.
    painter.setBrush(QColor(0x3a, 0x3f, 0x4d));
    painter.drawRoundedRect(QRectF(-28, -47, 56, 48), 5, 5);
    const QRectF screen(-21, -42, 42, 38);
    painter.setBrush(QColor(0xc4, 0xd6, 0x7a));
    painter.drawRect(screen);
    {
        //  A made-up game on it: a hill, a sun, and somebody who walks.
        painter.save();
        painter.setRenderHint(QPainter::Antialiasing, false);
        painter.setClipRect(screen);
        painter.setBrush(QColor(0x8f, 0xad, 0x55));
        for (int step = 0; step < 7; step++){
            painter.drawRect(QRectF(-21 + 3 * step, -14 - 2 * step, 45 - 6 * step, 2 * step + 12));
        }
        painter.setBrush(QColor(0x4b, 0x6e, 0x3f));
        painter.drawRect(QRectF(-21, -10, 42, 6));
        painter.drawRect(QRectF(10, -38, 7, 7));
        painter.setBrush(QColor(0x2a, 0x42, 0x30));
        painter.drawRect(QRectF(-12, -20, 6, 5));
        painter.drawRect(QRectF(-13, -15, 8, 3));
        painter.drawRect(QRectF(-12, -12, 2, 3));
        painter.drawRect(QRectF(-8, -12, 2, 3));
        painter.restore();
    }
    //  The d-pad and the buttons.
    painter.setBrush(QColor(0x3a, 0x3f, 0x4d));
    painter.drawRoundedRect(QRectF(-20, 10, 6, 18), 1.5, 1.5);
    painter.drawRoundedRect(QRectF(-26, 16, 18, 6), 1.5, 1.5);
    painter.setBrush(QColor(0xd0, 0x5a, 0x3c));
    painter.drawEllipse(QPointF(11, 23), 5.2, 5.2);
    painter.drawEllipse(QPointF(23, 16), 5.2, 5.2);
    painter.setBrush(QColor(0x9a, 0x98, 0x92));
    painter.drawRoundedRect(QRectF(-12, 38, 10, 4), 2, 2);
    painter.drawRoundedRect(QRectF(2, 38, 10, 4), 2, 2);
    painter.restore();

    draw_name(painter, name, 104);
    return image;
}

namespace{

//  A fruit of the card: a round one with a light on it, a leaf or a stem, and
//  (the big one) stripes.
struct CardFruit{
    double x;
    double y;
    double size;
    QRgb color;
    bool stripes;
    bool leaf;
};
void draw_fruit(QPainter& painter, const CardFruit& fruit){
    const QPointF middle(fruit.x, fruit.y);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor::fromRgb(fruit.color));
    painter.drawEllipse(middle, fruit.size, fruit.size);
    if (fruit.stripes){
        painter.save();
        painter.translate(middle);
        painter.rotate(20);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor(0x1c, 0x4f, 0x24), 2.6, Qt::SolidLine, Qt::RoundCap));
        for (const double width : {0.0, 0.45, 0.8}){
            painter.drawArc(QRectF(-fruit.size * width, -fruit.size + 1.5, 2 * fruit.size * width, 2 * fruit.size - 3), 90 * 16, 180 * 16);
            painter.drawArc(QRectF(-fruit.size * width, -fruit.size + 1.5, 2 * fruit.size * width, 2 * fruit.size - 3), 270 * 16, 180 * 16);
        }
        painter.restore();
        painter.setPen(Qt::NoPen);
    }
    if (fruit.leaf){
        painter.setBrush(QColor(0x5f, 0xa8, 0x3c));
        painter.drawEllipse(QPointF(fruit.x + 2.5, fruit.y - fruit.size), 3.6, 1.9);
    }
    painter.setBrush(QColor(0xff, 0xff, 0xff, 110));
    painter.drawEllipse(QPointF(fruit.x - fruit.size * 0.38, fruit.y - fruit.size * 0.42), fruit.size * 0.22, fruit.size * 0.16);
}

//  The ground of a card with rounded corners.
QImage card_with_ground(QRgb ground){
    QImage image(WIDTH, HEIGHT, QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor::fromRgb(ground));
    painter.drawRoundedRect(QRectF(0, 0, WIDTH, HEIGHT), 16, 16);
    return image;
}

//  A playing card around 0, 0, 44 by 62.
void draw_card_blank(QPainter& painter){
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 0, 0, 70));
    painter.drawRoundedRect(QRectF(-20, -28, 44, 62), 5, 5);
    painter.setBrush(QColor(0xf6, 0xf2, 0xe8));
    painter.drawRoundedRect(QRectF(-22, -31, 44, 62), 5, 5);
}

}   //  namespace

QImage make_dual_screen_card(const std::string& name, QRgb ground){
    QImage image = card_with_ground(ground);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);

    const QColor body(0xe9, 0xec, 0xf2);
    const QColor under(0xd3, 0xd8, 0xe2);
    const QColor dark(0x2b, 0x30, 0x40);
    painter.save();
    painter.translate(62, 64);
    painter.rotate(-5);
    //  The shadow, the two halves, and the hinge between them.
    painter.setBrush(QColor(0, 0, 0, 60));
    painter.drawRoundedRect(QRectF(-42, -50, 90, 108), 8, 8);
    painter.setBrush(body);
    painter.drawRoundedRect(QRectF(-45, -54, 90, 53), 7, 7);
    painter.setBrush(under);
    painter.drawRoundedRect(QRectF(-45, 3, 90, 52), 7, 7);
    painter.setBrush(QColor(0xa9, 0xb0, 0xbe));
    painter.drawRoundedRect(QRectF(-36, -3, 72, 7), 3, 3);
    //  The screens in their dark frames.
    painter.setBrush(dark);
    painter.drawRoundedRect(QRectF(-27, -49, 54, 43), 3, 3);
    painter.drawRoundedRect(QRectF(-27, 8, 54, 43), 3, 3);
    const QRectF top(-23.5, -45.5, 47, 36);
    const QRectF touch(-23.5, 11.5, 47, 36);
    {
        //  A made-up game: hills under an evening sky,
        painter.save();
        painter.setClipRect(top);
        painter.setBrush(QColor(0x8f, 0xc9, 0xee));
        painter.drawRect(top);
        painter.setBrush(QColor(0xff, 0xe2, 0x8a));
        painter.drawEllipse(QPointF(11, -36), 5, 5);
        painter.setBrush(QColor(0x7a, 0xb8, 0x6a));
        painter.drawEllipse(QPointF(-14, -8), 24, 15);
        painter.setBrush(QColor(0x4f, 0x95, 0x55));
        painter.drawEllipse(QPointF(16, -4), 26, 15);
        painter.restore();
    }
    //  and four choices to touch below it.
    painter.setBrush(QColor(0xf7, 0xf3, 0xe6));
    painter.drawRect(touch);
    static const QRgb CHOICES[4] = {
        qRgb(0xd9, 0x4a, 0x42), qRgb(0xe6, 0xa9, 0x2e), qRgb(0x4b, 0x9a, 0x5a), qRgb(0x3f, 0x74, 0xc4),
    };
    for (int choice = 0; choice < 4; choice++){
        painter.setBrush(QColor::fromRgb(CHOICES[choice]));
        painter.drawRoundedRect(QRectF(-20.5 + 21 * (choice % 2), 15 + 15.5 * (choice / 2), 20, 14), 2.5, 2.5);
    }
    //  The d-pad and the four buttons.
    painter.setBrush(dark);
    painter.drawRoundedRect(QRectF(-38, 20, 4, 13), 1, 1);
    painter.drawRoundedRect(QRectF(-42.5, 24.5, 13, 4), 1, 1);
    for (const QPointF& button : {QPointF(36, 21.5), QPointF(36, 31.5), QPointF(31, 26.5), QPointF(41, 26.5)}){
        painter.drawEllipse(button, 2.4, 2.4);
    }
    //  The pen, on a choice.
    painter.setPen(QPen(QColor(0, 0, 0, 70), 5, Qt::SolidLine, Qt::RoundCap));
    painter.drawLine(QPointF(14.5, 25), QPointF(47, -4));
    painter.setPen(QPen(QColor(0xff, 0xff, 0xff), 5, Qt::SolidLine, Qt::RoundCap));
    painter.drawLine(QPointF(15.5, 21), QPointF(47, -8));
    painter.setPen(QPen(dark, 2.4, Qt::SolidLine, Qt::RoundCap));
    painter.drawLine(QPointF(11.5, 24.7), QPointF(13.5, 22.8));
    painter.restore();

    draw_name(painter, name, 112);
    return image;
}

QImage make_fruit_box_card(const std::string& name, QRgb ground){
    QImage image = card_with_ground(ground);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);
    //  The back of the box, the fruits in it, and its sides and bottom before
    //  them.
    painter.setBrush(QColor(0xff, 0xf3, 0xd2));
    painter.drawRect(QRectF(25, 40, 82, 70));
    static const CardFruit FRUITS[] = {
        {48, 88, 21, qRgb(0x3f, 0x9a, 0x48), true, false},
        {80.5, 96, 13, qRgb(0xf0, 0x9a, 0x2e), false, true},
        {97.5, 82, 8.5, qRgb(0xd9, 0x3a, 0x3a), false, true},
        {77, 74, 9.5, qRgb(0xe8, 0xc8, 0x3c), false, false},
        {98.5, 101, 7.5, qRgb(0x8a, 0x4c, 0xb0), false, false},
        {66, 25, 9.5, qRgb(0xe8, 0xc8, 0x3c), false, false},
    };
    for (const CardFruit& fruit : FRUITS){
        draw_fruit(painter, fruit);
    }
    //  The way of the one that falls.
    painter.setPen(QPen(QColor(0xff, 0xff, 0xff, 170), 2, Qt::DotLine, Qt::RoundCap));
    painter.drawLine(QPointF(69, 40), QPointF(74, 58));
    painter.setPen(QPen(QColor(0x8c, 0x5a, 0x2a), 5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    painter.drawPolyline(QPolygonF{{QPointF(24.5, 40), QPointF(24.5, 111), QPointF(108.5, 111), QPointF(108.5, 40)}});

    draw_name(painter, name, 104);
    return image;
}

QImage make_playing_cards_card(const std::string& name, QRgb ground){
    QImage image = card_with_ground(ground);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, true);

    //  A spade.
    painter.save();
    painter.translate(42, 69);
    painter.rotate(-18);
    draw_card_blank(painter);
    {
        QPainterPath spade;
        spade.moveTo(0, -17);
        spade.cubicTo(3, -9, 14, -3, 14, 5);
        spade.cubicTo(14, 13, 4, 14, 1.5, 7);
        spade.lineTo(5, 16);
        spade.lineTo(-5, 16);
        spade.lineTo(-1.5, 7);
        spade.cubicTo(-4, 14, -14, 13, -14, 5);
        spade.cubicTo(-14, -3, -3, -9, 0, -17);
        painter.setBrush(QColor(0x2b, 0x30, 0x40));
        painter.drawPath(spade);
    }
    painter.restore();

    //  A heart.
    painter.save();
    painter.translate(94, 69);
    painter.rotate(18);
    draw_card_blank(painter);
    {
        QPainterPath heart;
        heart.moveTo(0, 15);
        heart.cubicTo(-4, 8, -14, 3, -14, -6);
        heart.cubicTo(-14, -15, -3, -15, 0, -7);
        heart.cubicTo(3, -15, 14, -15, 14, -6);
        heart.cubicTo(14, 3, 4, 8, 0, 15);
        painter.setBrush(QColor(0xd0, 0x3a, 0x3e));
        painter.drawPath(heart);
    }
    painter.restore();

    //  The wild one in front: a star with a ball at each point, a fool's cap
    //  seen from above.
    painter.save();
    painter.translate(68, 62);
    draw_card_blank(painter);
    {
        const double PI = 3.14159265358979;
        QPolygonF star;
        for (int point = 0; point < 10; point++){
            const double turn = -PI / 2 + point * PI / 5;
            const double reach = point % 2 == 0 ? 14 : 6;
            star << QPointF(reach * std::cos(turn), reach * std::sin(turn));
        }
        painter.setBrush(QColor(0x7a, 0x45, 0xb8));
        painter.drawPolygon(star);
        painter.setBrush(QColor(0xf0, 0xb0, 0x2e));
        for (int point = 0; point < 10; point += 2){
            painter.drawEllipse(star[point], 3.1, 3.1);
        }
        painter.drawEllipse(QPointF(0, 0), 3.4, 3.4);
    }
    painter.restore();

    draw_name(painter, name, 112);
    return image;
}

namespace{

void draw_name(QPainter& painter, const std::string& name, int left){
    //  Fonts need the GUI application; the tests that run without one get
    //  the ground.
    if (qobject_cast<QGuiApplication*>(QCoreApplication::instance()) == nullptr){
        return;
    }

    const QString text = QString::fromStdString(name);
    const int room = WIDTH - left - 2 * MARGIN;

    //  The largest size at which the name fits in two lines (not smaller than
    //  a legible size), and failing that in three.
    QFont font;
    font.setBold(true);
    QStringList lines;
    bool done = false;
    for (int max_lines = 2; max_lines <= MAX_LINES && !done; max_lines++){
        const int smallest = max_lines == MAX_LINES ? 12 : 24;
        for (int size = 34; size >= smallest; size -= 2){
            font.setPixelSize(size);
            const QFontMetrics metrics(font);
            lines = break_into_lines(text, metrics, room);
            done = (int)lines.size() <= max_lines &&
                std::all_of(lines.begin(), lines.end(), [&](const QString& line){
                    return metrics.horizontalAdvance(line) <= room;
                });
            if (done){
                break;
            }
        }
    }
    painter.setFont(font);
    painter.setPen(QColor(0xff, 0xff, 0xff));
    const QFontMetrics metrics(font);
    const int line_height = metrics.lineSpacing();
    const int total = line_height * (int)lines.size();
    const double top = (HEIGHT - total) / 2.0;
    for (int index = 0; index < lines.size(); index++){
        painter.drawText(
            QRectF(left + MARGIN, top + index * line_height, room, line_height),
            Qt::AlignCenter,
            lines[index]
        );
    }
}

}




}
}
}
