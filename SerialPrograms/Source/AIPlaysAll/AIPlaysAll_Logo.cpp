/*  AIPlaysAll Logo
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Common/Compiler.h"
#include <QPainter>
#include <QPainterPath>
#include "AIPlaysAll_Logo.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


void paint_logo(QPainter& painter, const QRectF& rect){
    const qreal side = qMin(rect.width(), rect.height());
    if (side <= 0){
        return;
    }
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    //  The drawing is 100 units wide and high.
    painter.translate(rect.left() + (rect.width() - side) / 2, rect.top() + (rect.height() - side) / 2);
    painter.scale(side / 100.0, side / 100.0);
    painter.setPen(Qt::NoPen);

    //  The four keys: the one at the top, turned a quarter each time.
    painter.setBrush(QColor(QRgb(LOGO_BLUE)));
    for (int turn = 0; turn < 4; turn++){
        painter.save();
        painter.translate(50, 50);
        painter.rotate(90.0 * turn);
        painter.translate(-50, -50);
        painter.drawRoundedRect(QRectF(38, 6, 24, 30), 5, 5);
        painter.restore();
    }

    //  The button in the middle, with "play" on it.
    painter.setBrush(QColor(0x0b, 0x0b, 0x0c));
    painter.drawEllipse(QPointF(50, 50), 12.5, 12.5);
    QPainterPath play;
    play.moveTo(46, 43.5);
    play.lineTo(57, 50);
    play.lineTo(46, 56.5);
    play.closeSubpath();
    const QColor white(0xf2, 0xf2, 0xf2);
    painter.setBrush(white);
    painter.setPen(QPen(white, 2.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawPath(play);

    painter.restore();
}



QPixmap app_icon_pixmap(int size){
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);

    //  The tile: black like the program's screens, with a thin light rim so
    //  that its shape shows on a dark task bar.
    const qreal rim = qMax<qreal>(1.0, size * 0.012);
    const QRectF tile(rim / 2, rim / 2, size - rim, size - rim);
    QPainterPath path;
    path.addRoundedRect(tile, size * ICON_TILE_RADIUS, size * ICON_TILE_RADIUS);
    painter.fillPath(path, QColor(0x0b, 0x0b, 0x0c));
    painter.setPen(QPen(QColor(255, 255, 255, 56), rim));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(path);
    painter.setPen(Qt::NoPen);

    const qreal width = size * ICON_MARK_WIDTH;
    paint_logo(painter, QRectF((size - width) / 2, (size - width) / 2, width, width));
    return pixmap;
}

QIcon app_icon(){
    QIcon icon;
    for (int size : {16, 20, 24, 32, 40, 48, 64, 128, 256}){
        icon.addPixmap(app_icon_pixmap(size));
    }
    return icon;
}




}
}
