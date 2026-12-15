/*  AIPlaysAll: the avatar of the commentator on the stream
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Drawn in a square of 100 by 100, scaled to the size asked.
 *
 */

#include <algorithm>
#include <cmath>
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <QRadialGradient>
#include "AIPlaysAll_Avatar.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Avatar{


const char* style_name(Style style){
    switch (style){
    case Style::ROBOT:      return "Robot";
    case Style::CONTROLLER: return "Controller";
    case Style::BLOB:       return "Blob";
    }
    return "Robot";
}
const char* mood_name(Mood mood){
    switch (mood){
    case Mood::CALM:        return "calm";
    case Mood::HAPPY:       return "happy";
    case Mood::SAD:         return "sad";
    case Mood::SURPRISED:   return "surprised";
    }
    return "calm";
}


namespace{

//  AIPlaysAll's blue, and the colours around it.
const QColor BLUE(0x2f, 0x7d, 0xff);
const QColor BLUE_DARK(0x1d, 0x55, 0xc4);
const QColor LIGHT(0x7a, 0xb8, 0xff);
const QColor NAVY(0x0b, 0x18, 0x30);
const QColor INK(0x06, 0x10, 0x22);
const QColor WHITE(0xf4, 0xf8, 0xff);
const QColor BLUSH(0xff, 0x8f, 0xb0, 150);
const QColor TONGUE(0xff, 0x6f, 0x8a);

QPen line_pen(const QColor& color, double width){
    QPen pen(color, width);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    return pen;
}

//  The eyes. "led": the robot's screen (one colour, no white).
void draw_eyes(
    QPainter& p, QPointF left, QPointF right, double r,
    Mood mood, bool blink, bool led, const QColor& colour
){
    for (int side = 0; side < 2; side++){
        const QPointF c = side == 0 ? left : right;
        //  The inner side: towards the other eye.
        const double inner = side == 0 ? 1 : -1;
        p.setBrush(Qt::NoBrush);
        if (blink && mood != Mood::SURPRISED){
            p.setPen(line_pen(led ? colour : INK, r * 0.5));
            p.drawLine(QPointF(c.x() - r, c.y()), QPointF(c.x() + r, c.y()));
            continue;
        }
        if (mood == Mood::HAPPY){
            //  ^ ^
            p.setPen(line_pen(led ? colour : INK, r * 0.55));
            QPainterPath arc;
            arc.moveTo(c.x() - r, c.y() + r * 0.35);
            arc.quadTo(c.x(), c.y() - r * 1.3, c.x() + r, c.y() + r * 0.35);
            p.drawPath(arc);
            continue;
        }
        const double grow = mood == Mood::SURPRISED ? 1.25 : 1.0;
        const double rx = r * grow;
        const double ry = r * grow * (led ? 1.0 : 1.2);
        if (led){
            p.setPen(Qt::NoPen);
            p.setBrush(colour);
            if (mood == Mood::SURPRISED){
                p.drawEllipse(c, rx, ry);
                p.setBrush(NAVY);
                p.drawEllipse(c, rx * 0.45, ry * 0.45);
            }else{
                p.drawRoundedRect(QRectF(c.x() - rx * 0.8, c.y() - ry, rx * 1.6, ry * 2), rx * 0.5, rx * 0.5);
            }
        }else{
            p.setPen(line_pen(INK, r * 0.22));
            p.setBrush(WHITE);
            p.drawEllipse(c, rx, ry);
            const double pupil = mood == Mood::SURPRISED ? 0.35 : 0.55;
            p.setPen(Qt::NoPen);
            p.setBrush(INK);
            const QPointF look(c.x() + inner * r * 0.15, c.y() + (mood == Mood::SAD ? r * 0.25 : r * 0.1));
            p.drawEllipse(look, rx * pupil, ry * pupil);
            p.setBrush(WHITE);
            p.drawEllipse(QPointF(look.x() - rx * pupil * 0.35, look.y() - ry * pupil * 0.4), rx * pupil * 0.3, rx * pupil * 0.3);
        }
        if (mood == Mood::SAD){
            //  Brows that go up towards the middle.
            p.setPen(line_pen(led ? colour : INK, r * 0.4));
            p.drawLine(
                QPointF(c.x() - inner * r * 1.0, c.y() - ry - r * 0.35),
                QPointF(c.x() + inner * r * 0.9, c.y() - ry - r * 0.95)
            );
        }
    }
}

//  The mouth, "w" wide around "c". "open": 0 closed to 1 wide open.
void draw_mouth(QPainter& p, QPointF c, double w, Mood mood, double open, bool led, const QColor& colour){
    const double half = w / 2;
    const QColor stroke = led ? colour : INK;
    open = std::clamp(open, 0.0, 1.0);
    if (open < 0.12){
        p.setBrush(Qt::NoBrush);
        p.setPen(line_pen(stroke, w * 0.14));
        QPainterPath path;
        switch (mood){
        case Mood::CALM:
            path.moveTo(c.x() - half * 0.8, c.y() - w * 0.04);
            path.quadTo(c.x(), c.y() + w * 0.22, c.x() + half * 0.8, c.y() - w * 0.04);
            break;
        case Mood::HAPPY:
            path.moveTo(c.x() - half, c.y() - w * 0.1);
            path.quadTo(c.x(), c.y() + w * 0.45, c.x() + half, c.y() - w * 0.1);
            break;
        case Mood::SAD:
            path.moveTo(c.x() - half * 0.75, c.y() + w * 0.12);
            path.quadTo(c.x(), c.y() - w * 0.22, c.x() + half * 0.75, c.y() + w * 0.12);
            break;
        case Mood::SURPRISED:
            p.setBrush(led ? colour : INK);
            p.setPen(Qt::NoPen);
            p.drawEllipse(c, w * 0.16, w * 0.2);
            return;
        }
        p.drawPath(path);
        return;
    }
    //  Open: a round mouth, as tall as "open" says.
    const double height = w * (0.18 + 0.5 * open);
    const double width = mood == Mood::SURPRISED ? w * 0.55 : w * (0.75 + 0.15 * open);
    QRectF box(c.x() - width / 2, c.y() - height * 0.35, width, height);
    QPainterPath path;
    if (mood == Mood::HAPPY){
        //  D on its side: flat on top.
        path.moveTo(box.topLeft());
        path.lineTo(box.topRight());
        path.cubicTo(box.right(), box.bottom() + height * 0.1, box.left(), box.bottom() + height * 0.1, box.left(), box.top());
        path.closeSubpath();
    }else{
        path.addEllipse(box);
    }
    if (led){
        p.setPen(Qt::NoPen);
        p.setBrush(colour);
        p.drawPath(path);
        return;
    }
    p.setPen(line_pen(INK, w * 0.1));
    p.setBrush(QColor(0x3a, 0x0e, 0x1c));
    p.drawPath(path);
    if (open > 0.35){
        p.save();
        p.setClipPath(path);
        p.setPen(Qt::NoPen);
        p.setBrush(TONGUE);
        p.drawEllipse(QPointF(c.x(), box.bottom()), width * 0.32, height * 0.35);
        p.restore();
    }
}

//  The play button of AIPlaysAll's logo: a triangle pointing right.
void draw_play(QPainter& p, QPointF c, double r, const QColor& colour){
    QPainterPath tri;
    tri.moveTo(c.x() - r * 0.6, c.y() - r * 0.8);
    tri.lineTo(c.x() + r * 0.9, c.y());
    tri.lineTo(c.x() - r * 0.6, c.y() + r * 0.8);
    tri.closeSubpath();
    p.setPen(line_pen(colour, r * 0.3));
    p.setBrush(colour);
    p.drawPath(tri);
}


void draw_robot(QPainter& p, Mood mood, double mouth, bool blink){
    //  Antenna with the play button.
    p.setPen(line_pen(INK, 3));
    p.drawLine(QPointF(50, 20), QPointF(50, 10));
    p.setBrush(WHITE);
    p.setPen(line_pen(INK, 2.5));
    p.drawEllipse(QPointF(50, 8), 6.5, 6.5);
    draw_play(p, QPointF(50.5, 8), 3.6, BLUE);
    //  Ears.
    p.setBrush(BLUE_DARK);
    p.setPen(line_pen(INK, 3));
    p.drawRoundedRect(QRectF(5, 42, 12, 24), 4, 4);
    p.drawRoundedRect(QRectF(83, 42, 12, 24), 4, 4);
    //  Head.
    QLinearGradient shade(0, 18, 0, 92);
    shade.setColorAt(0, LIGHT);
    shade.setColorAt(0.35, BLUE);
    shade.setColorAt(1, BLUE_DARK);
    p.setBrush(shade);
    p.drawRoundedRect(QRectF(13, 19, 74, 72), 16, 16);
    //  Screen.
    p.setBrush(NAVY);
    p.setPen(line_pen(INK, 2));
    p.drawRoundedRect(QRectF(21, 28, 58, 52), 10, 10);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 22));
    p.drawRoundedRect(QRectF(25, 31, 50, 8), 4, 4);
    const QColor led(0x8c, 0xe0, 0xff);
    draw_eyes(p, QPointF(38, 48), QPointF(62, 48), 6, mood, blink, true, led);
    if (mood == Mood::HAPPY){
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0xff, 0x8f, 0xb0, 170));
        p.drawEllipse(QPointF(28, 60), 4, 2.5);
        p.drawEllipse(QPointF(72, 60), 4, 2.5);
    }
    draw_mouth(p, QPointF(50, 66), 20, mood, mouth, true, led);
}

void draw_controller(QPainter& p, Mood mood, double mouth, bool blink){
    //  Shoulder buttons.
    p.setPen(line_pen(INK, 3));
    p.setBrush(BLUE_DARK);
    p.drawRoundedRect(QRectF(14, 22, 22, 10), 4, 4);
    p.drawRoundedRect(QRectF(64, 22, 22, 10), 4, 4);
    //  The body: a pad with two grips.
    QPainterPath pad;
    pad.addRoundedRect(QRectF(4, 28, 92, 48), 22, 22);
    QPainterPath left_grip;
    left_grip.addEllipse(QPointF(22, 74), 16, 18);
    QPainterPath right_grip;
    right_grip.addEllipse(QPointF(78, 74), 16, 18);
    const QPainterPath body = pad.united(left_grip).united(right_grip);
    QLinearGradient shade(0, 28, 0, 92);
    shade.setColorAt(0, LIGHT);
    shade.setColorAt(0.3, BLUE);
    shade.setColorAt(1, BLUE_DARK);
    p.setBrush(shade);
    p.drawPath(body);
    //  D-pad.
    p.setPen(Qt::NoPen);
    p.setBrush(NAVY);
    p.drawRoundedRect(QRectF(11, 47, 16, 5.5), 1.5, 1.5);
    p.drawRoundedRect(QRectF(16.25, 41.75, 5.5, 16), 1.5, 1.5);
    //  Four buttons.
    p.setBrush(WHITE);
    p.setPen(line_pen(INK, 1.5));
    p.drawEllipse(QPointF(81, 42), 3.4, 3.4);
    p.drawEllipse(QPointF(81, 55), 3.4, 3.4);
    p.drawEllipse(QPointF(74.5, 48.5), 3.4, 3.4);
    p.setBrush(LIGHT);
    p.drawEllipse(QPointF(87.5, 48.5), 3.4, 3.4);
    //  Face in the middle.
    draw_eyes(p, QPointF(40, 46), QPointF(60, 46), 6.5, mood, blink, false, INK);
    if (mood == Mood::HAPPY){
        p.setPen(Qt::NoPen);
        p.setBrush(BLUSH);
        p.drawEllipse(QPointF(33, 59), 4, 2.5);
        p.drawEllipse(QPointF(67, 59), 4, 2.5);
    }
    draw_mouth(p, QPointF(50, 62), 18, mood, mouth, false, INK);
}

void draw_blob(QPainter& p, Mood mood, double mouth, bool blink){
    //  A sprout with the play button.
    p.setBrush(Qt::NoBrush);
    p.setPen(line_pen(INK, 3));
    QPainterPath stem;
    stem.moveTo(50, 26);
    stem.quadTo(49, 16, 58, 12);
    p.drawPath(stem);
    p.setBrush(WHITE);
    p.setPen(line_pen(INK, 2.5));
    p.drawEllipse(QPointF(61, 10), 7.5, 7.5);
    draw_play(p, QPointF(61.6, 10), 4.2, BLUE);
    //  The body: round, a little wider at the bottom.
    QPainterPath body;
    body.moveTo(50, 24);
    body.cubicTo(78, 24, 92, 48, 92, 70);
    body.cubicTo(92, 88, 74, 94, 50, 94);
    body.cubicTo(26, 94, 8, 88, 8, 70);
    body.cubicTo(8, 48, 22, 24, 50, 24);
    QRadialGradient shade(QPointF(40, 44), 60);
    shade.setColorAt(0, QColor(0xb8, 0xdb, 0xff));
    shade.setColorAt(0.45, LIGHT);
    shade.setColorAt(1, BLUE);
    p.setBrush(shade);
    p.setPen(line_pen(INK, 3));
    p.drawPath(body);
    draw_eyes(p, QPointF(38, 56), QPointF(62, 56), 7.5, mood, blink, false, INK);
    if (mood == Mood::HAPPY || mood == Mood::CALM){
        p.setPen(Qt::NoPen);
        p.setBrush(mood == Mood::HAPPY ? BLUSH : QColor(0xff, 0x8f, 0xb0, 70));
        p.drawEllipse(QPointF(25, 70), 5, 3);
        p.drawEllipse(QPointF(75, 70), 5, 3);
    }
    draw_mouth(p, QPointF(50, 74), 16, mood, mouth, false, INK);
}

}


QImage draw(Style style, Mood mood, double mouth, bool blink, int size){
    if (size < 8){
        return QImage();
    }
    QImage image(size, size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.scale(size / 100.0, size / 100.0);
    switch (style){
    case Style::ROBOT:
        draw_robot(p, mood, mouth, blink);
        break;
    case Style::CONTROLLER:
        draw_controller(p, mood, mouth, blink);
        break;
    case Style::BLOB:
        draw_blob(p, mood, mouth, blink);
        break;
    }
    return image;
}


Mood mood_of(Commentary::Event event){
    using Commentary::Event;
    switch (event){
    case Event::BADGE:
    case Event::VOTE_WON:
    case Event::DETOUR_REACHED:
    case Event::CHAMPION:
    case Event::WELCOME:
    case Event::VIEWER_ASKS:
    case Event::CHAPTER:
    case Event::STREAM_START:
        return Mood::HAPPY;
    case Event::STORY_NOW:
        return Mood::CALM;
    case Event::BATTLE_LOST:
    case Event::DETOUR_MISSED:
        return Mood::SAD;
    case Event::SHINY:
    case Event::RESCUE:
        return Mood::SURPRISED;
    }
    return Mood::CALM;
}


namespace{
//  Without a voice the mouth moves while the line would be read aloud:
//  about 65 ms a letter, between 1.5 and 9 s.
int64_t reading_ms(size_t chars){
    return std::clamp<int64_t>((int64_t)chars * 65, 1500, 9000);
}
}

Pose pose_at(
    int64_t now,
    bool line, Commentary::Event event, int64_t line_age_ms, size_t line_chars,
    double voice_level
){
    Pose pose;
    if (line && line_age_ms >= 0 && line_age_ms < Commentary::SHOW_MS){
        pose.mood = mood_of(event);
    }
    if (voice_level >= 0){
        pose.mouth = std::clamp(voice_level * 5, 0.0, 1.0);
    }else if (line && line_age_ms >= 0 && line_age_ms < reading_ms(line_chars)){
        //  Open and shut about 4 times a second.
        pose.mouth = std::abs(std::sin((double)line_age_ms * 3.14159265358979 / 120.0)) * 0.8;
    }
    //  A blink of 150 ms every 4 s.
    pose.blink = now >= 0 && now % 4000 < 150;
    return pose;
}


std::string avatar_test_failures(){
    std::string failures;
    const auto check = [&failures](bool ok, const char* what){
        if (!ok){
            failures += std::string("Avatar: ") + what + "\n";
        }
    };
    using Commentary::Event;
    check(mood_of(Event::BADGE) == Mood::HAPPY, "a badge makes it happy");
    check(mood_of(Event::BATTLE_LOST) == Mood::SAD, "a lost battle makes it sad");
    check(mood_of(Event::SHINY) == Mood::SURPRISED, "a shiny surprises it");

    //  No line: calm, mouth shut.
    Pose idle = pose_at(1000, false, Event::BADGE, 0, 0, -1);
    check(idle.mood == Mood::CALM && idle.mouth == 0, "calm without a line");
    //  A line: the mood of its event, the mouth moves while it is read,
    //  and stops after.
    bool moved = false;
    for (int64_t t = 0; t < 1000; t += 40){
        Pose p = pose_at(1000 + t, true, Event::BADGE, t, 60, -1);
        moved |= p.mouth > 0.3;
        check(p.mood == Mood::HAPPY, "happy while a badge line shows");
    }
    check(moved, "the mouth moves while a line is read");
    check(pose_at(20000, true, Event::BADGE, 5000, 20, -1).mouth == 0, "the mouth stops after the line is read");
    check(pose_at(30000, true, Event::BADGE, Commentary::SHOW_MS + 1, 20, -1).mood == Mood::CALM, "calm after the line is gone");
    //  With a voice: the mouth follows how loud it is.
    check(pose_at(1000, true, Event::BADGE, 100, 60, 0).mouth == 0, "shut when the voice is quiet");
    check(pose_at(1000, true, Event::BADGE, 100, 60, 0.3).mouth == 1, "open when the voice is loud");
    //  Blinks now and then.
    check(pose_at(4000, false, Event::BADGE, 0, 0, -1).blink, "blinks");
    check(!pose_at(4500, false, Event::BADGE, 0, 0, -1).blink, "not always");

    //  Each figure draws something, in each mood, and keeps its corners free.
    for (int s = 0; s < STYLE_COUNT; s++){
        for (int m = 0; m < 4; m++){
            const QImage image = draw((Style)s, (Mood)m, m == 1 ? 0.8 : 0, false, 64);
            check(image.size() == QSize(64, 64), "the size asked");
            check(qAlpha(image.pixel(32, 36)) > 200, "the figure is drawn");
            check(qAlpha(image.pixel(0, 0)) == 0 && qAlpha(image.pixel(63, 0)) == 0, "transparent around it");
        }
    }
    check(draw(Style::ROBOT, Mood::CALM, 0, false, 4).isNull(), "nothing when too small");
    return failures;
}


}
}
}
