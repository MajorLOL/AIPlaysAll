/*  AIPlaysAll Button Map: which key of the keyboard is which button
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <QFontMetricsF>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QWidget>
#include "Common/Cpp/Options/KeyboardLayoutOption.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "ControllerInput/Keyboard/KeyboardHidButtons.h"
#include "NintendoSwitch/NintendoSwitch_Settings.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerButtons.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_VirtualControllerState.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController_from_Keyboard.h"
#include "NintendoSwitch/Controllers/Joycon/NintendoSwitch_Joycon_from_Keyboard.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Theme.h"
#include "AIPlaysAll_ButtonMap.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;


//  ---------------------------------------------------------------------
//  The keys of the settings
//  ---------------------------------------------------------------------

ButtonMapData button_map_from_settings(){
    ButtonMapData data;
    data.azerty = *GlobalSettings::instance().KEYBOARD_CONTROLS_LAYOUT == PokemonAutomation::KeyboardLayout::AZERTY;
    KeyboardMappingOption& mappings = ConsoleSettings::instance().KEYBOARD_MAPPINGS;
    for (const auto& row : mappings.PRO_CONTROLLER2.copy_snapshot()){
        const ProControllerDeltas deltas = row->snapshot();
        ButtonMapRow out;
        out.table = ButtonMapRow::PRO_CONTROLLER;
        out.label = QString::fromStdString(row->label);
        out.key = (int)(KeyboardKey)row->key;
        out.buttons = (uint32_t)deltas.buttons;
        out.dpad_x = deltas.dpad_x;
        out.dpad_y = deltas.dpad_y;
        out.left_x = deltas.left_x;
        out.left_y = deltas.left_y;
        out.right_x = deltas.right_x;
        out.right_y = deltas.right_y;
        data.rows.push_back(out);
    }
    const struct{
        JoyconFromKeyboardTable* table;
        ButtonMapRow::Table which;
    } joycons[] = {
        {&mappings.LEFT_JOYCON2, ButtonMapRow::LEFT_JOYCON},
        {&mappings.RIGHT_JOYCON2, ButtonMapRow::RIGHT_JOYCON},
    };
    for (const auto& joycon : joycons){
        for (const auto& row : joycon.table->copy_snapshot()){
            const JoyconDeltas deltas = row->snapshot();
            ButtonMapRow out;
            out.table = joycon.which;
            out.label = QString::fromStdString(row->label);
            out.key = (int)(KeyboardKey)row->key;
            out.buttons = (uint32_t)deltas.buttons;
            out.left_x = deltas.joystick_x;
            out.left_y = deltas.joystick_y;
            data.rows.push_back(out);
        }
    }
    return data;
}


QString button_map_key_name(int hid_key, bool azerty){
    const KeyboardKey key = (KeyboardKey)hid_key;
    if (azerty){
        //  What is printed on the key in that place (KeyboardInput_KeyMappings_AZERTY.cpp).
        switch (key){
        case KeyboardKey::KEY_A:            return "Q";
        case KeyboardKey::KEY_Q:            return "A";
        case KeyboardKey::KEY_W:            return "Z";
        case KeyboardKey::KEY_Z:            return "W";
        case KeyboardKey::KEY_M:            return ",";
        case KeyboardKey::KEY_SEMICOLON:    return "M";
        case KeyboardKey::KEY_1:            return "&";
        case KeyboardKey::KEY_2:            return QString::fromUtf8("\xc3\xa9");
        case KeyboardKey::KEY_3:            return "\"";
        case KeyboardKey::KEY_4:            return "'";
        case KeyboardKey::KEY_5:            return "(";
        case KeyboardKey::KEY_6:            return "-";
        case KeyboardKey::KEY_7:            return QString::fromUtf8("\xc3\xa8");
        case KeyboardKey::KEY_8:            return "_";
        case KeyboardKey::KEY_9:            return QString::fromUtf8("\xc3\xa7");
        case KeyboardKey::KEY_0:            return QString::fromUtf8("\xc3\xa0");
        case KeyboardKey::KEY_MINUS:        return ")";
        case KeyboardKey::KEY_LEFT_BRACE:   return "^";
        case KeyboardKey::KEY_RIGHT_BRACE:  return "$";
        case KeyboardKey::KEY_BACKSLASH:    return "*";
        case KeyboardKey::KEY_APOSTROPHE:   return QString::fromUtf8("\xc3\xb9");
        case KeyboardKey::KEY_GRAVE:        return QString::fromUtf8("\xc2\xb2");
        case KeyboardKey::KEY_COMMA:        return ";";
        case KeyboardKey::KEY_DOT:          return ":";
        case KeyboardKey::KEY_SLASH:        return "!";
        default:;
        }
    }
    if (key >= KeyboardKey::KEY_A && key <= KeyboardKey::KEY_Z){
        return QString(QChar('A' + (hid_key - (int)KeyboardKey::KEY_A)));
    }
    if (key >= KeyboardKey::KEY_1 && key <= KeyboardKey::KEY_9){
        return QString(QChar('1' + (hid_key - (int)KeyboardKey::KEY_1)));
    }
    if (key >= KeyboardKey::KEY_F1 && key <= KeyboardKey::KEY_F12){
        return "F" + QString::number(1 + hid_key - (int)KeyboardKey::KEY_F1);
    }
    if (key >= KeyboardKey::KEY_KP_1 && key <= KeyboardKey::KEY_KP_9){
        return tr_ui("Num") + " " + QString(QChar('1' + (hid_key - (int)KeyboardKey::KEY_KP_1)));
    }
    switch (key){
    case KeyboardKey::KEY_0:            return "0";
    case KeyboardKey::KEY_ENTER:        return tr_ui("Enter");
    case KeyboardKey::KEY_ESC:          return "Esc";
    case KeyboardKey::KEY_BACKSPACE:    return QString::fromUtf8("\xe2\x8c\xab");
    case KeyboardKey::KEY_TAB:          return "Tab";
    case KeyboardKey::KEY_SPACE:        return tr_ui("Space");
    case KeyboardKey::KEY_MINUS:        return "-";
    case KeyboardKey::KEY_EQUAL:        return "=";
    case KeyboardKey::KEY_LEFT_BRACE:   return "[";
    case KeyboardKey::KEY_RIGHT_BRACE:  return "]";
    case KeyboardKey::KEY_BACKSLASH:    return "\\";
    case KeyboardKey::KEY_HASHTILDE:    return "#";
    case KeyboardKey::KEY_SEMICOLON:    return ";";
    case KeyboardKey::KEY_APOSTROPHE:   return "'";
    case KeyboardKey::KEY_GRAVE:        return "`";
    case KeyboardKey::KEY_COMMA:        return ",";
    case KeyboardKey::KEY_DOT:          return ".";
    case KeyboardKey::KEY_SLASH:        return "/";
    case KeyboardKey::KEY_CAPS_LOCK:    return "Caps";
    case KeyboardKey::KEY_INSERT:       return "Insert";
    case KeyboardKey::KEY_HOME:         return "Home";
    case KeyboardKey::KEY_PAGE_UP:      return "PgUp";
    case KeyboardKey::KEY_DELETE:       return "Del";
    case KeyboardKey::KEY_END:          return "End";
    case KeyboardKey::KEY_PAGE_DOWN:    return "PgDn";
    case KeyboardKey::KEY_RIGHT:        return QString::fromUtf8("\xe2\x86\x92");
    case KeyboardKey::KEY_LEFT:         return QString::fromUtf8("\xe2\x86\x90");
    case KeyboardKey::KEY_DOWN:         return QString::fromUtf8("\xe2\x86\x93");
    case KeyboardKey::KEY_UP:           return QString::fromUtf8("\xe2\x86\x91");
    case KeyboardKey::KEY_KP_SLASH:     return tr_ui("Num") + " /";
    case KeyboardKey::KEY_KP_ASTERISK:  return tr_ui("Num") + " *";
    case KeyboardKey::KEY_KP_MINUS:     return tr_ui("Num") + " -";
    case KeyboardKey::KEY_KP_PLUS:      return tr_ui("Num") + " +";
    case KeyboardKey::KEY_KP_ENTER:     return tr_ui("Enter");
    case KeyboardKey::KEY_KP_0:         return tr_ui("Num") + " 0";
    case KeyboardKey::KEY_KP_DOT:       return tr_ui("Num") + " .";
    case KeyboardKey::KEY_LEFT_CTRL:
    case KeyboardKey::KEY_RIGHT_CTRL:   return "Ctrl";
    case KeyboardKey::KEY_LEFT_SHIFT:
    case KeyboardKey::KEY_RIGHT_SHIFT:  return "Shift";
    case KeyboardKey::KEY_LEFT_ALT:
    case KeyboardKey::KEY_RIGHT_ALT:    return "Alt";
    default:;
    }
    return "#" + QString::number(hid_key);
}



namespace{


//  ---------------------------------------------------------------------
//  The pads, drawn by hand in the style of the pictures of the setup
//  (AIPlaysAll_Setup.cpp, "The pictures of the consoles are drawn here by
//  hand"): light from the top, a sheen, a thin rim. No logo.
//  ---------------------------------------------------------------------

constexpr double CW = 1200.0;   //  the canvas
constexpr double CH = 560.0;

QColor with_alpha(QColor color, int alpha){
    color.setAlpha(alpha);
    return color;
}

//  An outline that is the same on both sides: the left half from the top of
//  the middle down to the bottom of the middle, then the right half mirrored.
struct Curve{
    QPointF c1;
    QPointF c2;
    QPointF to;
};
QPainterPath mirrored_outline(double cx, const QPointF& start, const std::vector<Curve>& left){
    auto mirror = [cx](const QPointF& point){
        return QPointF(2 * cx - point.x(), point.y());
    };
    QPainterPath path;
    path.moveTo(start);
    for (const Curve& curve : left){
        path.cubicTo(curve.c1, curve.c2, curve.to);
    }
    for (size_t c = left.size(); c-- > 0;){
        const QPointF from = c == 0 ? start : left[c - 1].to;
        path.cubicTo(mirror(left[c].c2), mirror(left[c].c1), mirror(from));
    }
    path.closeSubpath();
    return path;
}
void body(QPainter& p, const QPainterPath& shape, const QColor& light, const QColor& dark, const QColor& rim){
    p.save();
    p.setBrush(Qt::NoBrush);
    for (int i = 5; i >= 1; i--){
        QPen pen(QColor(0, 0, 0, 18), 4.0 * i);
        pen.setJoinStyle(Qt::RoundJoin);
        p.setPen(pen);
        p.drawPath(shape.translated(0, 8));
    }
    p.restore();
    const QRectF box = shape.boundingRect();
    QLinearGradient fill(0, box.top(), 0, box.bottom());
    fill.setColorAt(0, light);
    fill.setColorAt(0.5, mix_colors(light, dark, 0.45));
    fill.setColorAt(1, dark);
    p.setPen(Qt::NoPen);
    p.setBrush(fill);
    p.drawPath(shape);
    p.save();
    p.setClipPath(shape);
    QRadialGradient sheen(QPointF(box.center().x(), box.top() + box.height() * 0.18), box.width() * 0.5);
    sheen.setColorAt(0, QColor(255, 255, 255, 36));
    sheen.setColorAt(1, QColor(255, 255, 255, 0));
    p.setBrush(sheen);
    p.drawRect(box);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(255, 255, 255, 40), 6));
    p.drawPath(shape.translated(0, 4));
    p.setPen(QPen(QColor(0, 0, 0, 54), 12));
    p.drawPath(shape.translated(0, -7));
    p.restore();
    p.setPen(QPen(rim, 1.6));
    p.setBrush(Qt::NoBrush);
    p.drawPath(shape);
    p.setPen(Qt::NoPen);
}
void round_button(QPainter& p, const QPointF& c, double r, const QColor& color){
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 90));
    p.drawEllipse(QPointF(c.x(), c.y() + r * 0.1), r * 1.13, r * 1.13);
    QRadialGradient fill(QPointF(c.x() - r * 0.35, c.y() - r * 0.45), r * 1.6);
    fill.setColorAt(0, mix_colors(color, Qt::white, 0.28));
    fill.setColorAt(0.55, color);
    fill.setColorAt(1, color.darker(160));
    p.setBrush(fill);
    p.drawEllipse(c, r, r);
    p.setBrush(QColor(255, 255, 255, 56));
    p.drawEllipse(QPointF(c.x() - r * 0.28, c.y() - r * 0.46), r * 0.42, r * 0.22);
}
void letter(QPainter& p, const QPointF& c, double px, const QString& text, const QColor& color){
    QFont font;
    font.setPixelSize(std::max(1, (int)std::lround(px)));
    font.setBold(true);
    p.setFont(font);
    p.setPen(color);
    p.drawText(QRectF(c.x() - px * 2, c.y() - px, px * 4, px * 2), Qt::AlignCenter, text);
    p.setPen(Qt::NoPen);
}
void stick(QPainter& p, const QPointF& c, double r, const QColor& well, const QColor& cap){
    p.setPen(Qt::NoPen);
    QRadialGradient hole(c, r);
    hole.setColorAt(0.6, well);
    hole.setColorAt(1, mix_colors(well, Qt::black, 0.5));
    p.setBrush(hole);
    p.drawEllipse(c, r, r);
    p.setBrush(QColor(0, 0, 0, 110));
    p.drawEllipse(QPointF(c.x(), c.y() + r * 0.1), r * 0.8, r * 0.8);
    QLinearGradient side(0, c.y() - r * 0.76, 0, c.y() + r * 0.76);
    side.setColorAt(0, mix_colors(cap, Qt::white, 0.3));
    side.setColorAt(1, cap.darker(150));
    p.setBrush(side);
    p.drawEllipse(c, r * 0.76, r * 0.76);
    QLinearGradient top(0, c.y() - r * 0.58, 0, c.y() + r * 0.58);
    top.setColorAt(0, cap.darker(140));
    top.setColorAt(1, mix_colors(cap, Qt::white, 0.16));
    p.setBrush(top);
    p.drawEllipse(c, r * 0.58, r * 0.58);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(0, 0, 0, 60), std::max(1.0, r * 0.05)));
    p.drawEllipse(c, r * 0.66, r * 0.66);
    p.setPen(Qt::NoPen);
}
void cross(QPainter& p, const QPointF& c, double size, double arm, const QColor& color){
    QPainterPath shape;
    shape.addRoundedRect(QRectF(c.x() - arm / 2, c.y() - size, arm, 2 * size), arm * 0.22, arm * 0.22);
    shape.addRoundedRect(QRectF(c.x() - size, c.y() - arm / 2, 2 * size, arm), arm * 0.22, arm * 0.22);
    shape = shape.simplified();
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 90));
    p.drawPath(shape.translated(0, size * 0.06));
    QLinearGradient fill(0, c.y() - size, 0, c.y() + size);
    fill.setColorAt(0, mix_colors(color, Qt::white, 0.22));
    fill.setColorAt(1, color.darker(140));
    p.setBrush(fill);
    p.drawPath(shape);
    QRadialGradient dimple(c, arm * 0.42);
    dimple.setColorAt(0, color.darker(150));
    dimple.setColorAt(1, color);
    p.setBrush(dimple);
    p.drawEllipse(c, arm * 0.36, arm * 0.36);
}
void pill(QPainter& p, const QRectF& box, const QColor& color){
    const double r = std::min(box.width(), box.height()) / 2;
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 90));
    p.drawRoundedRect(box.translated(0, 1.5), r, r);
    QLinearGradient fill(0, box.top(), 0, box.bottom());
    fill.setColorAt(0, mix_colors(color, Qt::white, 0.25));
    fill.setColorAt(1, color.darker(130));
    p.setBrush(fill);
    p.drawRoundedRect(box, r, r);
}
//  A shoulder button seen from the front: a rounded bar behind the body.
void shoulder(QPainter& p, const QRectF& box, const QColor& color){
    QLinearGradient fill(0, box.top(), 0, box.bottom());
    fill.setColorAt(0, mix_colors(color, Qt::white, 0.22));
    fill.setColorAt(1, color.darker(150));
    p.setPen(QPen(color.lighter(130), 1.2));
    p.setBrush(fill);
    p.drawRoundedRect(box, box.height() * 0.45, box.height() * 0.45);
    p.setPen(Qt::NoPen);
}
//  A button at the back of the pad, seen through it: an outline only.
void back_button(QPainter& p, const QRectF& box, const QColor& color){
    QPen pen(color, 1.6, Qt::DashLine);
    p.setPen(pen);
    p.setBrush(with_alpha(color, 40));
    p.drawRoundedRect(box, box.width() / 2, box.width() / 2);
    p.setPen(Qt::NoPen);
}
//  The small house of HOME.
void home_button(QPainter& p, const QPointF& c, double r, const QColor& color, const QColor& mark){
    round_button(p, c, r, color);
    QPolygonF house({
        QPointF(c.x(), c.y() - r * 0.5), QPointF(c.x() + r * 0.5, c.y() - r * 0.05),
        QPointF(c.x() + r * 0.34, c.y() - r * 0.05), QPointF(c.x() + r * 0.34, c.y() + r * 0.45),
        QPointF(c.x() - r * 0.34, c.y() + r * 0.45), QPointF(c.x() - r * 0.34, c.y() - r * 0.05),
        QPointF(c.x() - r * 0.5, c.y() - r * 0.05),
    });
    p.setBrush(mark);
    p.drawPolygon(house);
}
void capture_button(QPainter& p, const QPointF& c, double half, const QColor& color, const QColor& mark){
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 90));
    p.drawRoundedRect(QRectF(c.x() - half, c.y() - half + 1.5, 2 * half, 2 * half), half * 0.3, half * 0.3);
    p.setBrush(color);
    p.drawRoundedRect(QRectF(c.x() - half, c.y() - half, 2 * half, 2 * half), half * 0.3, half * 0.3);
    p.setBrush(mark);
    p.drawEllipse(c, half * 0.42, half * 0.42);
}
void minus_mark(QPainter& p, const QPointF& c, double size, const QColor& color){
    pill(p, QRectF(c.x() - size, c.y() - size * 0.3, 2 * size, size * 0.6), color);
}
void plus_mark(QPainter& p, const QPointF& c, double size, const QColor& color){
    pill(p, QRectF(c.x() - size, c.y() - size * 0.3, 2 * size, size * 0.6), color);
    pill(p, QRectF(c.x() - size * 0.3, c.y() - size, size * 0.6, 2 * size), color);
}
//  A small arrow on a button of the left Joy-Con.
void arrow_mark(QPainter& p, const QPointF& c, double size, double angle, const QColor& color){
    QTransform turn;
    turn.translate(c.x(), c.y());
    turn.rotate(angle);
    p.setBrush(color);
    p.drawPolygon(turn.map(QPolygonF({
        QPointF(0, -size * 0.6), QPointF(size * 0.55, size * 0.35), QPointF(-size * 0.55, size * 0.35),
    })));
}



//  ---------------------------------------------------------------------
//  What is shown: a pad and the key caps round it
//  ---------------------------------------------------------------------

enum class Pad{
    SWITCH2_PRO,
    SWITCH1_PRO,
    JOYCON_UPRIGHT,
    JOYCON_SIDEWAYS,
};
constexpr int PAD_COUNT = 4;

//  A group of key caps with a name and a line to the button.
struct Callout{
    QString title;
    //  Where it is: "pos" is its top left, top right or top middle by "align".
    QPointF pos;
    Qt::Alignment align = Qt::AlignLeft;
    std::vector<QPointF> anchors;
    double ring = 0;            //  a ring round the first anchor (a group of buttons)

    //  One button: its keys in a row.
    QStringList keys;
    //  Four directions (and the middle) of a stick, a d-pad or four
    //  buttons: a cross of key caps, cell = (y + 1) * 3 + (x + 1).
    bool grid = false;
    std::array<QStringList, 9> cells;
    std::array<QString, 9> badges;
    QString note;               //  under the cross

    //  Laid out.
    QRectF box;
    QRectF title_box;
    QRectF caps_box;
    struct Cap{
        QRectF rect;
        QString text;
        QString badge;
    };
    std::vector<Cap> caps;
    QRectF note_box;
};

struct Theme{
    QColor text;
    QColor muted;
    QColor accent;
    QColor accent_text;
    QColor cap;
    QColor surface;
    QColor line;
};

constexpr double CAP_H = 30;
constexpr double CAP_GAP = 4;
constexpr double TITLE_H = 20;

QFont cap_font(){
    QFont font;
    font.setPixelSize(13);
    font.setBold(true);
    return font;
}
QFont title_font(){
    QFont font;
    font.setPixelSize(12);
    font.setBold(true);
    return font;
}
QFont note_font(){
    QFont font;
    font.setPixelSize(11);
    return font;
}
double cap_width(const QString& text){
    const QFontMetricsF metrics(cap_font());
    return std::max(CAP_H, metrics.horizontalAdvance(text) + 16);
}

void layout_callout(Callout& c){
    c.caps.clear();
    const QFontMetricsF title_metrics(title_font());
    const double title_w = c.title.isEmpty() ? 0 : title_metrics.horizontalAdvance(c.title);
    double w = 0;
    double h = 0;
    if (!c.grid){
        //  The name and the keys on one line, the name on the side away
        //  from the pad: in front of the keys on the left, after them on
        //  the right.
        const bool name_after = (c.align & Qt::AlignLeft) && !(c.align & (Qt::AlignRight | Qt::AlignHCenter));
        const double name_w = title_w > 0 ? title_w + 10 : 0;
        QStringList keys = c.keys;
        if (keys.isEmpty()){
            keys.append(QString::fromUtf8("\xe2\x80\x93"));
        }
        double x = name_after ? 0 : name_w;
        for (const QString& key : keys){
            const double kw = cap_width(key);
            c.caps.push_back({QRectF(x, 0, kw, CAP_H), key, QString()});
            x += kw + 6;
        }
        const double caps_left = name_after ? 0 : name_w;
        const double caps_w = x - 6 - caps_left;
        w = caps_w + name_w;
        h = CAP_H;
        c.caps_box = QRectF(caps_left, 0, caps_w, CAP_H);
        c.title_box = name_after ? QRectF(caps_w + 10, 0, title_w, CAP_H) : QRectF(0, 0, title_w, CAP_H);
    }else{
        //  Several keys in each direction (the d-pad on the letters and on
        //  the number pad): a cross for each, side by side.
        size_t count = 0;
        bool same = true;
        for (const QStringList& cell : c.cells){
            if (cell.isEmpty()){
                continue;
            }
            if (count == 0){
                count = (size_t)cell.size();
            }else if ((size_t)cell.size() != count){
                same = false;
            }
        }
        const size_t crosses = same && count >= 2 ? std::min<size_t>(count, 3) : 1;
        double x = 0;
        const double top = c.title.isEmpty() ? 0 : TITLE_H;
        for (size_t k = 0; k < crosses; k++){
            std::array<QString, 9> text;
            for (size_t i = 0; i < 9; i++){
                if (c.cells[i].isEmpty()){
                    continue;
                }
                text[i] = crosses > 1 ? c.cells[i][(qsizetype)k] : c.cells[i].join(" / ");
            }
            double cols[3] = {0, 0, 0};
            for (size_t i = 0; i < 9; i++){
                if (!text[i].isEmpty()){
                    cols[i % 3] = std::max(cols[i % 3], cap_width(text[i]));
                }
            }
            for (double& col : cols){
                col = std::max(col, CAP_H);
            }
            double col_x[3] = {x, x + cols[0] + CAP_GAP, x + cols[0] + cols[1] + 2 * CAP_GAP};
            for (size_t i = 0; i < 9; i++){
                if (text[i].isEmpty()){
                    continue;
                }
                const double kw = cap_width(text[i]);
                const size_t col = i % 3;
                const size_t row = i / 3;
                const double cx = col_x[col] + (cols[col] - kw) / 2;
                c.caps.push_back({QRectF(cx, top + row * (CAP_H + CAP_GAP), kw, CAP_H), text[i], k == 0 ? c.badges[i] : QString()});
            }
            x += cols[0] + cols[1] + cols[2] + 2 * CAP_GAP + 16;
        }
        w = std::max(x - 16, title_w);
        h = top + 3 * CAP_H + 2 * CAP_GAP;
        c.title_box = QRectF(0, 0, w, TITLE_H - 4);
        c.caps_box = QRectF(0, top, x - 16, 3 * CAP_H + 2 * CAP_GAP);
        if (!c.note.isEmpty()){
            const QFontMetricsF note_metrics(note_font());
            const double nw = note_metrics.horizontalAdvance(c.note);
            w = std::max(w, nw);
            c.note_box = QRectF(0, h + 4, w, 16);
            h += 20;
        }
    }
    double left = c.pos.x();
    if (c.align & Qt::AlignRight){
        left -= w;
    }else if (c.align & Qt::AlignHCenter){
        left -= w / 2;
    }
    const QPointF shift(left, c.pos.y());
    //  Right-aligned: the title and the caps hug the pad side.
    if (c.grid && (c.align & (Qt::AlignRight | Qt::AlignHCenter))){
        const double dx = (c.align & Qt::AlignRight) ? w - c.caps_box.width() : (w - c.caps_box.width()) / 2;
        for (auto& cap : c.caps){
            cap.rect.translate(dx, 0);
        }
        c.caps_box.translate(dx, 0);
    }
    c.box = QRectF(shift, QSizeF(w, h));
    c.title_box.translate(shift);
    c.caps_box.translate(shift);
    c.note_box.translate(shift);
    for (auto& cap : c.caps){
        cap.rect.translate(shift);
    }
}

//  Where the line leaves the group: on the side that faces the button.
QPointF line_start(const Callout& c, const QPointF& anchor){
    const QRectF& b = c.caps_box;
    if (anchor.x() > b.right()){
        return QPointF(b.right() + 5, std::clamp(anchor.y(), b.top() + 8, b.bottom() - 8));
    }
    if (anchor.x() < b.left()){
        return QPointF(b.left() - 5, std::clamp(anchor.y(), b.top() + 8, b.bottom() - 8));
    }
    if (anchor.y() > b.bottom()){
        return QPointF(std::clamp(anchor.x(), b.left() + 8, b.right() - 8), b.bottom() + 5);
    }
    return QPointF(std::clamp(anchor.x(), b.left() + 8, b.right() - 8), b.top() - 5);
}

void paint_lines(QPainter& p, const Callout& c, const Theme& t, bool lit){
    const QColor color = with_alpha(t.accent, lit ? 255 : 150);
    for (const QPointF& anchor : c.anchors){
        const QPointF from = line_start(c, anchor);
        QPen pen(color, lit ? 2.0 : 1.4);
        pen.setCapStyle(Qt::RoundCap);
        p.setPen(pen);
        p.drawLine(from, anchor);
        p.setPen(Qt::NoPen);
        p.setBrush(with_alpha(Qt::black, 140));
        p.drawEllipse(anchor, 5.5, 5.5);
        p.setBrush(color);
        p.drawEllipse(anchor, 3.6, 3.6);
    }
    if (c.ring > 0 && !c.anchors.empty()){
        QPen pen(with_alpha(t.accent, lit ? 230 : 120), lit ? 2.2 : 1.6);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(c.anchors[0], c.ring, c.ring);
        p.setPen(Qt::NoPen);
    }
}

void paint_callout(QPainter& p, const Callout& c, const Theme& t, bool lit){
    if (!c.title.isEmpty()){
        p.setFont(title_font());
        p.setPen(lit ? t.accent : t.muted);
        Qt::Alignment align = Qt::AlignVCenter;
        if (c.grid){
            align |= (c.align & Qt::AlignRight) ? Qt::AlignRight : (c.align & Qt::AlignHCenter) ? Qt::AlignHCenter : Qt::AlignLeft;
        }else{
            align |= Qt::AlignLeft;
        }
        p.drawText(c.title_box, align, c.title);
    }
    for (const auto& cap : c.caps){
        const QRectF& r = cap.rect;
        //  The key: its side under it, the top a little lighter, a rim in the color of the theme.
        p.setPen(Qt::NoPen);
        p.setBrush(t.cap.darker(160));
        p.drawRoundedRect(r.translated(0, 3), 7, 7);
        QLinearGradient fill(0, r.top(), 0, r.bottom());
        fill.setColorAt(0, mix_colors(t.cap, Qt::white, lit ? 0.16 : 0.10));
        fill.setColorAt(1, t.cap);
        p.setBrush(fill);
        p.setPen(QPen(with_alpha(t.accent, lit ? 255 : 150), lit ? 1.6 : 1.2));
        p.drawRoundedRect(r, 7, 7);
        p.setFont(cap_font());
        p.setPen(t.text);
        p.drawText(r, Qt::AlignCenter, cap.text);
        if (!cap.badge.isEmpty()){
            const QPointF at(r.left() + 1, r.top() + 1);
            p.setPen(Qt::NoPen);
            p.setBrush(t.accent);
            p.drawEllipse(at, 7.5, 7.5);
            QFont font;
            font.setPixelSize(10);
            font.setBold(true);
            p.setFont(font);
            p.setPen(t.accent_text);
            p.drawText(QRectF(at.x() - 8, at.y() - 8, 16, 16), Qt::AlignCenter, cap.badge);
        }
    }
    if (!c.note.isEmpty()){
        p.setFont(note_font());
        p.setPen(t.muted);
        Qt::Alignment align = Qt::AlignTop | ((c.align & Qt::AlignRight) ? Qt::AlignRight : (c.align & Qt::AlignHCenter) ? Qt::AlignHCenter : Qt::AlignLeft);
        p.drawText(c.note_box, align, c.note);
    }
    p.setPen(Qt::NoPen);
}



//  ---------------------------------------------------------------------
//  The keys for each button
//  ---------------------------------------------------------------------

//  Which rows count for a pad: the table, and for the Joy-Con the rows of
//  the way it is held ("Vertical: " or "Sideways: ") and the rows of both.
struct Keys{
    const ButtonMapData& data;
    ButtonMapRow::Table table;
    int joycon_mode;    //  0: not a Joy-Con, 1: upright, 2: sideways

    bool counts(const ButtonMapRow& row) const{
        if (row.table != table || row.key == 0){
            return false;
        }
        if (joycon_mode == 0){
            return true;
        }
        const bool vertical = row.label.startsWith("Vertical");
        const bool sideways = row.label.startsWith("Sideways");
        if (!vertical && !sideways){
            return true;
        }
        return joycon_mode == 1 ? vertical : sideways;
    }
    template <typename Test>
    QStringList where(Test test) const{
        QStringList out;
        for (const ButtonMapRow& row : data.rows){
            if (!counts(row) || !test(row)){
                continue;
            }
            const QString name = button_map_key_name(row.key, data.azerty);
            if (!out.contains(name)){
                out.append(name);
            }
        }
        return out;
    }
    QStringList button(uint32_t flag) const{
        return where([flag](const ButtonMapRow& row){
            return row.buttons == flag && row.dpad_x == 0 && row.dpad_y == 0
                && row.left_x == 0 && row.left_y == 0 && row.right_x == 0 && row.right_y == 0;
        });
    }
};

int cell_of(int x, int y){
    return (y + 1) * 3 + (x + 1);
}
//  Turned for a Joy-Con held sideways: "turn" 0 none, -1 a quarter to the
//  left (the left Joy-Con), +1 a quarter to the right (the right one).
void turned(int turn, int& x, int& y){
    if (turn < 0){
        const int nx = y;
        y = -x;
        x = nx;
    }else if (turn > 0){
        const int nx = -y;
        y = x;
        x = nx;
    }
}

enum class Stick{ LEFT, RIGHT, DPAD };
void fill_stick(Callout& c, const Keys& keys, Stick which, int turn, uint32_t click){
    c.grid = true;
    for (int y = -1; y <= 1; y++){
        for (int x = -1; x <= 1; x++){
            if (x == 0 && y == 0){
                continue;
            }
            int vx = x;
            int vy = y;
            turned(turn, vx, vy);
            c.cells[(size_t)cell_of(vx, vy)] = keys.where([which, x, y](const ButtonMapRow& row){
                if (row.buttons != 0){
                    return false;
                }
                switch (which){
                case Stick::LEFT:   return row.left_x == x && row.left_y == y && row.right_x == 0 && row.right_y == 0 && row.dpad_x == 0 && row.dpad_y == 0;
                case Stick::RIGHT:  return row.right_x == x && row.right_y == y && row.left_x == 0 && row.left_y == 0 && row.dpad_x == 0 && row.dpad_y == 0;
                case Stick::DPAD:   return row.dpad_x == x && row.dpad_y == y && row.left_x == 0 && row.left_y == 0 && row.right_x == 0 && row.right_y == 0;
                }
                return false;
            });
        }
    }
    if (click != 0){
        c.cells[4] = keys.button(click);
        if (!c.cells[4].isEmpty()){
            c.note = tr_ui("In the middle: press the stick in");
        }
    }
}
//  Four buttons in a diamond (A B X Y, or the arrows of the left Joy-Con).
struct Face{
    uint32_t flag;
    int x;
    int y;
    const char* badge;
};
void fill_face(Callout& c, const Keys& keys, const std::vector<Face>& face, int turn){
    c.grid = true;
    for (const Face& f : face){
        int x = f.x;
        int y = f.y;
        turned(turn, x, y);
        c.cells[(size_t)cell_of(x, y)] = keys.button(f.flag);
        c.badges[(size_t)cell_of(x, y)] = f.badge;
    }
}

Callout single(const QString& title, const QStringList& keys, QPointF pos, Qt::Alignment align, QPointF anchor){
    Callout c;
    c.title = title;
    c.keys = keys;
    c.pos = pos;
    c.align = align;
    c.anchors.push_back(anchor);
    return c;
}
Callout group(const QString& title, QPointF pos, Qt::Alignment align, QPointF anchor, double ring){
    Callout c;
    c.title = title;
    c.pos = pos;
    c.align = align;
    c.anchors.push_back(anchor);
    c.ring = ring;
    return c;
}

const std::vector<Face>& abxy(){
    static const std::vector<Face> face{
        {BUTTON_X, 0, -1, "X"}, {BUTTON_A, 1, 0, "A"}, {BUTTON_B, 0, 1, "B"}, {BUTTON_Y, -1, 0, "Y"},
    };
    return face;
}
const std::vector<Face>& arrows(){
    static const std::vector<Face> face{
        {BUTTON_UP, 0, -1, ""}, {BUTTON_RIGHT, 1, 0, ""}, {BUTTON_DOWN, 0, 1, ""}, {BUTTON_LEFT, -1, 0, ""},
    };
    return face;
}



//  ---------------------------------------------------------------------
//  The Pro Controller (Switch 2 and the first Switch)
//  ---------------------------------------------------------------------

//  Where its parts are on the canvas.
namespace Pro{
    constexpr double CX = 600;
    const QPointF LEFT_STICK(472, 250);
    const QPointF DPAD(530, 334);
    const QPointF RIGHT_STICK(670, 334);
    const QPointF FACE(730, 250);
    constexpr double FACE_SPREAD = 32;
    const QPointF MINUS(548, 206);
    const QPointF PLUS(652, 206);
    const QPointF CAPTURE(565, 244);
    const QPointF HOME(635, 244);
    const QPointF C_BUTTON(600, 286);
    const QRectF L(398, 146, 108, 24);
    const QRectF ZL(410, 126, 84, 22);
    const QRectF GL(396, 352, 14, 50);
}
QRectF mirrored(const QRectF& r){
    return QRectF(2 * Pro::CX - r.right(), r.top(), r.width(), r.height());
}

void draw_pro(QPainter& p, bool switch2){
    using namespace Pro;
    const QColor light = switch2 ? QColor(70, 73, 84) : QColor(56, 58, 66);
    const QColor dark = switch2 ? QColor(30, 32, 38) : QColor(20, 21, 25);
    const QColor rim = switch2 ? QColor(108, 112, 126) : QColor(86, 90, 102);
    const QColor button = QColor(30, 31, 36);
    const QColor mark(150, 154, 166);

    shoulder(p, ZL, QColor(44, 46, 54));
    shoulder(p, mirrored(ZL), QColor(44, 46, 54));
    shoulder(p, L, QColor(58, 61, 70));
    shoulder(p, mirrored(L), QColor(58, 61, 70));

    const QPainterPath shape = mirrored_outline(CX, QPointF(CX, 178), {
        {QPointF(560, 176), QPointF(500, 158), QPointF(452, 160)},
        {QPointF(410, 162), QPointF(390, 190), QPointF(386, 228)},
        {QPointF(380, 290), QPointF(358, 372), QPointF(378, 424)},
        {QPointF(392, 466), QPointF(430, 486), QPointF(456, 474)},
        {QPointF(486, 462), QPointF(500, 420), QPointF(522, 404)},
        {QPointF(546, 396), QPointF(578, 396), QPointF(CX, 396)},
    });
    body(p, shape, light, dark, rim);
    if (switch2){
        //  The Switch 2's has light grips at the back, seen at the bottom.
        p.save();
        p.setClipPath(shape);
        p.setBrush(QColor(200, 204, 212, 36));
        p.drawRect(QRectF(340, 440, 520, 60));
        p.restore();
        back_button(p, GL, QColor(170, 176, 190));
        back_button(p, mirrored(GL), QColor(170, 176, 190));
    }

    stick(p, LEFT_STICK, 36, QColor(12, 12, 15), QColor(52, 55, 64));
    stick(p, RIGHT_STICK, 36, QColor(12, 12, 15), QColor(52, 55, 64));
    cross(p, DPAD, 28, 18, button);
    const char* letters[4] = {"X", "A", "B", "Y"};
    const QPointF at[4] = {
        QPointF(FACE.x(), FACE.y() - FACE_SPREAD), QPointF(FACE.x() + FACE_SPREAD, FACE.y()),
        QPointF(FACE.x(), FACE.y() + FACE_SPREAD), QPointF(FACE.x() - FACE_SPREAD, FACE.y()),
    };
    for (int i = 0; i < 4; i++){
        round_button(p, at[i], 14, button);
        letter(p, at[i], 13, letters[i], mark);
    }
    minus_mark(p, MINUS, 10, button);
    plus_mark(p, PLUS, 10, button);
    capture_button(p, CAPTURE, 8, button, QColor(70, 73, 82));
    home_button(p, HOME, 10, button, mark);
    if (switch2){
        round_button(p, C_BUTTON, 8, button);
        letter(p, C_BUTTON, 9, "C", mark);
    }
}

std::vector<Callout> pro_callouts(const ButtonMapData& data, bool switch2){
    using namespace Pro;
    const Keys keys{data, ButtonMapRow::PRO_CONTROLLER, 0};
    std::vector<Callout> out;
    const double LX = 336;          //  the right edge of the groups on the left
    const double RX = 2 * CX - LX;  //  the left edge of those on the right

    out.push_back(single("ZL", keys.button(BUTTON_ZL), QPointF(LX, 80), Qt::AlignRight, QPointF(ZL.left() + 18, ZL.center().y())));
    out.push_back(single("L", keys.button(BUTTON_L), QPointF(LX, 122), Qt::AlignRight, QPointF(L.left() + 14, L.center().y())));
    out.push_back(single("ZR", keys.button(BUTTON_ZR), QPointF(RX, 80), Qt::AlignLeft, QPointF(mirrored(ZL).right() - 18, ZL.center().y())));
    out.push_back(single("R", keys.button(BUTTON_R), QPointF(RX, 122), Qt::AlignLeft, QPointF(mirrored(L).right() - 14, L.center().y())));

    Callout left = group(tr_ui("Left stick"), QPointF(LX, 176), Qt::AlignRight, LEFT_STICK, 0);
    fill_stick(left, keys, Stick::LEFT, 0, BUTTON_LCLICK);
    out.push_back(left);
    Callout dpad = group(tr_ui("D-pad"), QPointF(LX, 330), Qt::AlignRight, DPAD, 34);
    fill_stick(dpad, keys, Stick::DPAD, 0, 0);
    out.push_back(dpad);
    Callout face = group(tr_ui("Buttons"), QPointF(RX, 176), Qt::AlignLeft, FACE, FACE_SPREAD + 22);
    fill_face(face, keys, abxy(), 0);
    out.push_back(face);
    Callout right = group(tr_ui("Right stick"), QPointF(RX, 330), Qt::AlignLeft, RIGHT_STICK, 0);
    fill_stick(right, keys, Stick::RIGHT, 0, BUTTON_RCLICK);
    out.push_back(right);

    //  Over the pad, each straight above its button.
    out.push_back(single("Capture", keys.button(BUTTON_CAPTURE), QPointF(CX - 14, 14), Qt::AlignRight, CAPTURE));
    out.push_back(single(QString::fromUtf8("\xe2\x88\x92"), keys.button(BUTTON_MINUS), QPointF(CX - 46, 54), Qt::AlignRight, MINUS));
    out.push_back(single("HOME", keys.button(BUTTON_HOME), QPointF(CX + 14, 14), Qt::AlignLeft, HOME));
    out.push_back(single("+", keys.button(BUTTON_PLUS), QPointF(CX + 46, 54), Qt::AlignLeft, PLUS));
    if (switch2){
        out.push_back(single("C", keys.button(BUTTON_C), QPointF(CX, 480), Qt::AlignHCenter, C_BUTTON));
        out.push_back(single(tr_ui("GL (back)"), keys.button(BUTTON_GL), QPointF(CX - 70, 480), Qt::AlignRight, GL.center()));
        out.push_back(single(tr_ui("GR (back)"), keys.button(BUTTON_GR), QPointF(CX + 70, 480), Qt::AlignLeft, mirrored(GL).center()));
    }
    return out;
}



//  ---------------------------------------------------------------------
//  The Joy-Con, upright or sideways
//  ---------------------------------------------------------------------

//  The parts of a left Joy-Con held upright, round its middle; the right
//  one is the same mirrored, with its own parts.
namespace JC{
    constexpr double HW = 58;       //  half the width
    constexpr double HH = 170;      //  half the height
    const QPointF STICK_L(-2, -92);
    const QPointF FACE_L(-2, 12);
    const QPointF MINUS_L(27, -142);
    const QPointF CAPTURE_L(21, 94);
    const QPointF FACE_R(2, -92);
    const QPointF STICK_R(2, 12);
    const QPointF PLUS_R(-27, -142);
    const QPointF HOME_R(-21, 94);
    const QPointF C_R(-21, 126);
    const QRectF L(-54, -188, 80, 22);
    const QRectF ZL(-46, -204, 62, 18);
    const QPointF SL_L(HW + 3, -56);     //  the rail: SL at the top on the left Joy-Con
    const QPointF SR_L(HW + 3, 56);
    constexpr double FACE_SPREAD = 26;
}

QPointF jc_mirror(const QPointF& p){
    return QPointF(-p.x(), p.y());
}
QRectF jc_mirror(const QRectF& r){
    return QRectF(-r.right(), r.top(), r.width(), r.height());
}

void draw_joycon(QPainter& p, bool right, const QTransform& where){
    using namespace JC;
    p.save();
    p.setTransform(where, true);
    const QColor accent = right ? QColor(236, 96, 92) : QColor(72, 176, 232);
    const QColor button = QColor(30, 31, 36);
    const QColor mark(150, 154, 166);

    const QRectF l = right ? jc_mirror(L) : L;
    const QRectF zl = right ? jc_mirror(ZL) : ZL;
    shoulder(p, zl, QColor(44, 46, 54));
    shoulder(p, l, QColor(58, 61, 70));

    //  Round at the outer side, nearly square at the rail.
    QPainterPath shape;
    const double r = HW;
    const double s = 10;
    if (!right){
        shape.moveTo(HW - s, -HH);
        shape.lineTo(-HW + r, -HH);
        shape.arcTo(QRectF(-HW, -HH, 2 * r, 2 * r), 90, 90);
        shape.lineTo(-HW, HH - r);
        shape.arcTo(QRectF(-HW, HH - 2 * r, 2 * r, 2 * r), 180, 90);
        shape.lineTo(HW - s, HH);
        shape.arcTo(QRectF(HW - 2 * s, HH - 2 * s, 2 * s, 2 * s), 270, 90);
        shape.lineTo(HW, -HH + s);
        shape.arcTo(QRectF(HW - 2 * s, -HH, 2 * s, 2 * s), 0, 90);
    }else{
        shape.moveTo(-HW + s, -HH);
        shape.lineTo(HW - r, -HH);
        shape.arcTo(QRectF(HW - 2 * r, -HH, 2 * r, 2 * r), 90, -90);
        shape.lineTo(HW, HH - r);
        shape.arcTo(QRectF(HW - 2 * r, HH - 2 * r, 2 * r, 2 * r), 0, -90);
        shape.lineTo(-HW + s, HH);
        shape.arcTo(QRectF(-HW, HH - 2 * s, 2 * s, 2 * s), 270, -90);
        shape.lineTo(-HW, -HH + s);
        shape.arcTo(QRectF(-HW, -HH, 2 * s, 2 * s), 180, -90);
    }
    shape.closeSubpath();
    //  The light from the top of the screen, also when it is turned.
    body(p, shape, QColor(70, 73, 84), QColor(32, 34, 40), QColor(108, 112, 126));
    //  The rail, in the Joy-Con's color, with SL and SR on it.
    const double rail_x = right ? -HW - 4 : HW - 2;
    p.setBrush(accent);
    p.drawRoundedRect(QRectF(rail_x, -HH + 14, 6, 2 * HH - 28), 3, 3);
    const QPointF sl = right ? jc_mirror(SR_L) : SL_L;
    const QPointF sr = right ? jc_mirror(SL_L) : SR_L;
    pill(p, QRectF(sl.x() - 3.5, sl.y() - 20, 7, 40), QColor(40, 42, 50));
    pill(p, QRectF(sr.x() - 3.5, sr.y() - 20, 7, 40), QColor(40, 42, 50));

    if (!right){
        stick(p, STICK_L, 30, QColor(12, 12, 15), QColor(52, 55, 64));
        const double angles[4] = {0, 90, 180, 270};
        for (int i = 0; i < 4; i++){
            int x = i == 1 ? 1 : i == 3 ? -1 : 0;
            int y = i == 0 ? -1 : i == 2 ? 1 : 0;
            const QPointF at(FACE_L.x() + x * FACE_SPREAD, FACE_L.y() + y * FACE_SPREAD);
            round_button(p, at, 12, button);
            arrow_mark(p, at, 9, angles[i], mark);
        }
        minus_mark(p, MINUS_L, 9, button);
        capture_button(p, CAPTURE_L, 7, button, QColor(70, 73, 82));
    }else{
        stick(p, STICK_R, 30, QColor(12, 12, 15), QColor(52, 55, 64));
        const char* letters[4] = {"X", "A", "B", "Y"};
        for (int i = 0; i < 4; i++){
            int x = i == 1 ? 1 : i == 3 ? -1 : 0;
            int y = i == 0 ? -1 : i == 2 ? 1 : 0;
            const QPointF at(FACE_R.x() + x * FACE_SPREAD, FACE_R.y() + y * FACE_SPREAD);
            round_button(p, at, 12, button);
            //  The letters stay upright for whoever holds it.
            p.save();
            p.translate(at);
            p.rotate(-std::atan2(where.m12(), where.m11()) * 180.0 / 3.14159265358979);
            letter(p, QPointF(0, 0), 11, letters[i], mark);
            p.restore();
        }
        plus_mark(p, PLUS_R, 9, button);
        home_button(p, HOME_R, 9, button, mark);
        round_button(p, C_R, 7, button);
        letter(p, C_R, 8, "C", mark);
    }
    p.restore();
}

std::vector<Callout> joycon_callouts(const ButtonMapData& data, bool sideways, const QTransform& left_at, const QTransform& right_at){
    using namespace JC;
    std::vector<Callout> out;
    const Keys lk{data, ButtonMapRow::LEFT_JOYCON, sideways ? 2 : 1};
    const Keys rk{data, ButtonMapRow::RIGHT_JOYCON, sideways ? 2 : 1};
    auto L_ = [&](const QPointF& p){ return left_at.map(p); };
    auto R_ = [&](const QPointF& p){ return right_at.map(jc_mirror(p)); };
    auto Rr = [&](const QPointF& p){ return right_at.map(p); };     //  already a point of the right one
    const int lturn = sideways ? -1 : 0;
    const int rturn = sideways ? 1 : 0;

    if (!sideways){
        //  Left Joy-Con at x 330, right one at x 870 (see make_view).
        const double LX = 236;
        const double MX1 = 410;     //  the inner groups of the left one
        const double MX2 = 790;     //  and of the right one
        const double RX = 964;
        out.push_back(single("ZL", lk.button(BUTTON_ZL), QPointF(LX, 40), Qt::AlignRight, L_(QPointF(ZL.left() + 12, ZL.center().y()))));
        out.push_back(single("L", lk.button(BUTTON_L), QPointF(LX, 80), Qt::AlignRight, L_(QPointF(L.left() + 10, L.center().y()))));
        Callout stick_l = group(tr_ui("Stick"), QPointF(LX, 140), Qt::AlignRight, L_(STICK_L), 0);
        fill_stick(stick_l, lk, Stick::LEFT, lturn, BUTTON_LCLICK);
        out.push_back(stick_l);
        Callout face_l = group(tr_ui("Arrow buttons"), QPointF(LX, 300), Qt::AlignRight, L_(FACE_L), FACE_SPREAD + 20);
        fill_face(face_l, lk, arrows(), lturn);
        out.push_back(face_l);
        out.push_back(single(QString::fromUtf8("\xe2\x88\x92"), lk.button(BUTTON_MINUS), QPointF(MX1, 64), Qt::AlignLeft, L_(MINUS_L)));
        out.push_back(single("SL", lk.button(BUTTON_LEFT_SL), QPointF(MX1, 200), Qt::AlignLeft, L_(SL_L)));
        out.push_back(single("SR", lk.button(BUTTON_LEFT_SR), QPointF(MX1, 340), Qt::AlignLeft, L_(SR_L)));
        out.push_back(single("Capture", lk.button(BUTTON_CAPTURE), QPointF(MX1, 470), Qt::AlignLeft, L_(CAPTURE_L)));

        out.push_back(single("ZR", rk.button(BUTTON_ZR), QPointF(RX, 40), Qt::AlignLeft, R_(QPointF(ZL.left() + 12, ZL.center().y()))));
        out.push_back(single("R", rk.button(BUTTON_R), QPointF(RX, 80), Qt::AlignLeft, R_(QPointF(L.left() + 10, L.center().y()))));
        Callout face_r = group(tr_ui("Buttons"), QPointF(RX, 140), Qt::AlignLeft, Rr(FACE_R), FACE_SPREAD + 20);
        fill_face(face_r, rk, abxy(), rturn);
        out.push_back(face_r);
        Callout stick_r = group(tr_ui("Stick"), QPointF(RX, 300), Qt::AlignLeft, Rr(STICK_R), 0);
        fill_stick(stick_r, rk, Stick::LEFT, rturn, BUTTON_RCLICK);
        out.push_back(stick_r);
        out.push_back(single("+", rk.button(BUTTON_PLUS), QPointF(MX2, 64), Qt::AlignRight, Rr(PLUS_R)));
        out.push_back(single("SR", rk.button(BUTTON_RIGHT_SR), QPointF(MX2, 200), Qt::AlignRight, R_(SL_L)));
        out.push_back(single("SL", rk.button(BUTTON_RIGHT_SL), QPointF(MX2, 340), Qt::AlignRight, R_(SR_L)));
        out.push_back(single("HOME", rk.button(BUTTON_HOME), QPointF(MX2, 430), Qt::AlignRight, Rr(HOME_R)));
        out.push_back(single("C", rk.button(BUTTON_C), QPointF(MX2, 470), Qt::AlignRight, Rr(C_R)));
    }else{
        //  Turned: the rail with SL and SR on top; the stick of both at
        //  the left, the buttons at the right.
        const QPointF ls = L_(STICK_L);
        const QPointF lf = L_(FACE_L);
        Callout stick_l = group(tr_ui("Stick"), QPointF(ls.x() + 42, 350), Qt::AlignRight, ls, 0);
        fill_stick(stick_l, lk, Stick::LEFT, lturn, BUTTON_LCLICK);
        out.push_back(stick_l);
        Callout face_l = group(tr_ui("Arrow buttons"), QPointF(lf.x() - 37, 350), Qt::AlignLeft, lf, FACE_SPREAD + 20);
        fill_face(face_l, lk, arrows(), lturn);
        out.push_back(face_l);
        out.push_back(single(QString::fromUtf8("\xe2\x88\x92"), lk.button(BUTTON_MINUS), QPointF(L_(MINUS_L).x() + 10, 132), Qt::AlignRight, L_(MINUS_L)));
        out.push_back(single("SL", lk.button(BUTTON_LEFT_SL), QPointF(L_(SL_L).x() + 14, 76), Qt::AlignRight, L_(SL_L)));
        out.push_back(single("SR", lk.button(BUTTON_LEFT_SR), QPointF(L_(SR_L).x() - 14, 76), Qt::AlignLeft, L_(SR_L)));
        out.push_back(single("Capture", lk.button(BUTTON_CAPTURE), QPointF(L_(CAPTURE_L).x() - 12, 132), Qt::AlignLeft, L_(CAPTURE_L)));
        out.push_back(single("ZL", lk.button(BUTTON_ZL), QPointF(120, 236), Qt::AlignRight, L_(QPointF(ZL.left() + 12, ZL.center().y()))));
        out.push_back(single("L", lk.button(BUTTON_L), QPointF(120, 286), Qt::AlignRight, L_(QPointF(L.left() + 10, L.center().y()))));

        const QPointF rs = Rr(STICK_R);
        const QPointF rf = Rr(FACE_R);
        Callout stick_r = group(tr_ui("Stick"), QPointF(rs.x() + 42, 350), Qt::AlignRight, rs, 0);
        fill_stick(stick_r, rk, Stick::LEFT, rturn, BUTTON_RCLICK);
        out.push_back(stick_r);
        Callout face_r = group(tr_ui("Buttons"), QPointF(rf.x() - 37, 350), Qt::AlignLeft, rf, FACE_SPREAD + 20);
        fill_face(face_r, rk, abxy(), rturn);
        out.push_back(face_r);
        out.push_back(single("SL", rk.button(BUTTON_RIGHT_SL), QPointF(R_(SR_L).x() + 14, 76), Qt::AlignRight, R_(SR_L)));
        out.push_back(single("SR", rk.button(BUTTON_RIGHT_SR), QPointF(R_(SL_L).x() - 14, 76), Qt::AlignLeft, R_(SL_L)));
        out.push_back(single("HOME", rk.button(BUTTON_HOME), QPointF(Rr(HOME_R).x() + 12, 132), Qt::AlignRight, Rr(HOME_R)));
        out.push_back(single("C", rk.button(BUTTON_C), QPointF(Rr(C_R).x() - 50, 236), Qt::AlignRight, Rr(C_R)));
        out.push_back(single("+", rk.button(BUTTON_PLUS), QPointF(Rr(PLUS_R).x() - 10, 132), Qt::AlignLeft, Rr(PLUS_R)));
        out.push_back(single("ZR", rk.button(BUTTON_ZR), QPointF(CW - 120, 236), Qt::AlignLeft, R_(QPointF(ZL.left() + 12, ZL.center().y()))));
        out.push_back(single("R", rk.button(BUTTON_R), QPointF(CW - 120, 286), Qt::AlignLeft, R_(QPointF(L.left() + 10, L.center().y()))));
    }
    return out;
}

QTransform joycon_place(double x, double y, double angle){
    QTransform t;
    t.translate(x, y);
    t.rotate(angle);
    return t;
}
void joycon_places(bool sideways, QTransform& left, QTransform& right){
    if (!sideways){
        left = joycon_place(330, 300, 0);
        right = joycon_place(870, 300, 0);
    }else{
        left = joycon_place(340, 260, -90);
        right = joycon_place(860, 260, 90);
    }
}



//  ---------------------------------------------------------------------
//  The widget
//  ---------------------------------------------------------------------

class ButtonMapView : public QWidget{
public:
    ButtonMapView(QWidget* parent, std::function<ButtonMapData()> source, int first_pad)
        : QWidget(parent)
        , m_source(std::move(source))
        , m_pad((Pad)std::clamp(first_pad, 0, PAD_COUNT - 1))
    {
        setObjectName("ppButtonMap");
        setMouseTracking(true);
        setMinimumSize(720, 420);
        reload();
        on_language_changed(this, [this]{
            reload();
        });
    }

    QSize sizeHint() const override{
        return QSize(1200, 700);
    }

    void reload(){
        m_data = m_source ? m_source() : button_map_from_settings();
        build();
        update();
    }
    void set_pad(int pad){
        m_pad = (Pad)std::clamp(pad, 0, PAD_COUNT - 1);
        m_hover = -1;
        build();
        update();
    }

private:
    static QString pad_name(Pad pad){
        switch (pad){
        case Pad::SWITCH2_PRO:      return tr_ui("Switch 2 Pro Controller");
        case Pad::SWITCH1_PRO:      return tr_ui("Switch Pro Controller");
        case Pad::JOYCON_UPRIGHT:   return tr_ui("Joy-Con upright");
        case Pad::JOYCON_SIDEWAYS:  return tr_ui("Joy-Con sideways");
        }
        return QString();
    }

    void build(){
        switch (m_pad){
        case Pad::SWITCH2_PRO:
            m_callouts = pro_callouts(m_data, true);
            break;
        case Pad::SWITCH1_PRO:
            m_callouts = pro_callouts(m_data, false);
            break;
        case Pad::JOYCON_UPRIGHT:
        case Pad::JOYCON_SIDEWAYS:{
            QTransform left;
            QTransform right;
            const bool sideways = m_pad == Pad::JOYCON_SIDEWAYS;
            joycon_places(sideways, left, right);
            m_callouts = joycon_callouts(m_data, sideways, left, right);
            break;
        }
        }
        for (Callout& c : m_callouts){
            layout_callout(c);
        }
    }

    Theme theme() const{
        const ThemeColors& colors = theme_colors();
        Theme t;
        t.text = colors.text;
        t.muted = colors.muted;
        t.accent = colors.accent;
        t.accent_text = colors.accent_text;
        t.surface = colors.surface;
        t.line = colors.line;
        //  The key caps stay dark in the Day theme too: they lie on the dark pad's ground.
        t.cap = colors.dark ? mix_colors(colors.surface, Qt::white, 0.04) : QColor(44, 46, 54);
        if (!colors.dark){
            t.text = QColor(240, 240, 244);
        }
        return t;
    }

    //  The tabs along the top, the canvas, the line along the bottom.
    QRectF tabs_rect() const{
        return QRectF(0, 0, width(), 44);
    }
    QRectF canvas_rect() const{
        return QRectF(0, 52, width(), std::max(10.0, height() - 52.0 - 30.0));
    }
    QTransform canvas_transform() const{
        const QRectF area = canvas_rect();
        const double scale = std::min(area.width() / CW, area.height() / CH);
        QTransform t;
        t.translate(area.center().x() - CW * scale / 2, area.top() + (area.height() - CH * scale) / 2);
        t.scale(scale, scale);
        return t;
    }
    std::vector<QRectF> tab_rects() const{
        QFont tab_font;
        tab_font.setPixelSize(13);
        tab_font.setBold(true);
        const QFontMetricsF metrics(tab_font);
        std::vector<double> widths;
        double total = 0;
        for (int i = 0; i < PAD_COUNT; i++){
            widths.push_back(metrics.horizontalAdvance(pad_name((Pad)i)) + 32);
            total += widths.back();
        }
        total += 4 * 2 + (PAD_COUNT - 1) * 4;
        double x = (width() - total) / 2 + 4;
        std::vector<QRectF> out;
        for (double w : widths){
            out.emplace_back(x, 8, w, 30);
            x += w + 4;
        }
        return out;
    }

    void paintEvent(QPaintEvent*) override{
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::TextAntialiasing, true);
        const ThemeColors& colors = theme_colors();
        const Theme t = theme();

        //  The tabs: a bar of choices, the chosen one in the color of the theme.
        const std::vector<QRectF> tabs = tab_rects();
        const QRectF bar = QRectF(tabs.front().left() - 4, 4, tabs.back().right() - tabs.front().left() + 8, 38);
        p.setPen(QPen(colors.line, 1));
        p.setBrush(colors.surface_alt);
        p.drawRoundedRect(bar, 19, 19);
        QFont tab_font;
        tab_font.setPixelSize(13);
        tab_font.setBold(true);
        p.setFont(tab_font);
        for (int i = 0; i < PAD_COUNT; i++){
            const QRectF& r = tabs[(size_t)i];
            const bool chosen = (Pad)i == m_pad;
            const bool hover = i == m_hover_tab;
            p.setPen(Qt::NoPen);
            if (chosen){
                p.setBrush(colors.accent);
                p.drawRoundedRect(r, 15, 15);
            }else if (hover){
                p.setBrush(mix_colors(colors.surface_alt, colors.text, 0.08));
                p.drawRoundedRect(r, 15, 15);
            }
            p.setPen(chosen ? colors.accent_text : hover ? colors.text : colors.muted);
            p.drawText(r, Qt::AlignCenter, pad_name((Pad)i));
        }

        //  The canvas: a glow behind the pad, the pad, the lines, the keys.
        const QRectF area = canvas_rect();
        p.save();
        p.setTransform(canvas_transform());
        QRadialGradient glow(QPointF(CW / 2, CH * 0.52), CW * 0.36);
        glow.setColorAt(0, with_alpha(colors.accent, colors.dark ? 34 : 50));
        glow.setColorAt(1, with_alpha(colors.accent, 0));
        p.setPen(Qt::NoPen);
        p.setBrush(glow);
        p.drawEllipse(QPointF(CW / 2, CH * 0.52), CW * 0.36, CW * 0.36);
        if (!colors.dark){
            //  The pads are dark: a dark ground under them in the Day theme.
            p.setBrush(QColor(28, 29, 34));
            p.drawRoundedRect(QRectF(0, 0, CW, CH), 18, 18);
        }
        switch (m_pad){
        case Pad::SWITCH2_PRO:
            draw_pro(p, true);
            break;
        case Pad::SWITCH1_PRO:
            draw_pro(p, false);
            break;
        case Pad::JOYCON_UPRIGHT:
        case Pad::JOYCON_SIDEWAYS:{
            QTransform left;
            QTransform right;
            joycon_places(m_pad == Pad::JOYCON_SIDEWAYS, left, right);
            draw_joycon(p, false, left);
            draw_joycon(p, true, right);
            break;
        }
        }
        for (size_t i = 0; i < m_callouts.size(); i++){
            paint_lines(p, m_callouts[i], t, (int)i == m_hover);
        }
        for (size_t i = 0; i < m_callouts.size(); i++){
            paint_callout(p, m_callouts[i], t, (int)i == m_hover);
        }
        p.restore();

        //  Where the keys come from.
        QFont foot_font;
        foot_font.setPixelSize(12);
        p.setFont(foot_font);
        p.setPen(colors.muted);
        QString line = tr_ui("The keys of your settings: Settings > Nintendo Switch > Keyboard to Controller Mappings. Change a key there.");
        if (m_data.azerty){
            line += " " + tr_ui("Shown for an AZERTY keyboard.");
        }
        p.drawText(QRectF(12, area.bottom() + 4, width() - 24, 24), Qt::AlignCenter, line);
    }

    void mouseMoveEvent(QMouseEvent* event) override{
        const QPointF at = event->position();
        int tab = -1;
        const std::vector<QRectF> tabs = tab_rects();
        for (size_t i = 0; i < tabs.size(); i++){
            if (tabs[i].contains(at)){
                tab = (int)i;
            }
        }
        int hover = -1;
        const QPointF in = canvas_transform().inverted().map(at);
        for (size_t i = 0; i < m_callouts.size(); i++){
            if (m_callouts[i].box.adjusted(-6, -6, 6, 6).contains(in)){
                hover = (int)i;
            }
        }
        if (tab != m_hover_tab || hover != m_hover){
            m_hover_tab = tab;
            m_hover = hover;
            setCursor(tab >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
            update();
        }
    }
    void leaveEvent(QEvent*) override{
        m_hover_tab = -1;
        m_hover = -1;
        update();
    }
    void mousePressEvent(QMouseEvent* event) override{
        const std::vector<QRectF> tabs = tab_rects();
        for (size_t i = 0; i < tabs.size(); i++){
            if (tabs[i].contains(event->position())){
                set_pad((int)i);
                return;
            }
        }
    }
    void resizeEvent(QResizeEvent*) override{
        update();
    }

private:
    std::function<ButtonMapData()> m_source;
    Pad m_pad;
    ButtonMapData m_data;
    std::vector<Callout> m_callouts;
    int m_hover = -1;
    int m_hover_tab = -1;
};


}



QWidget* make_button_map(QWidget* parent, std::function<ButtonMapData()> source, int first_pad){
    return new ButtonMapView(parent, std::move(source), first_pad);
}



}
}
