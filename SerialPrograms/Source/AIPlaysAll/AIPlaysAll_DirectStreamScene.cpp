/*  AIPlaysAll Direct Stream: the scene of a stream without OBS
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <random>
#include <QDateTime>
#include <QFont>
#include <QFontMetrics>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QSslSocket>
#include <QTextLayout>
#include "AIPlaysAll_StreamPanel.h"
#include "AIPlaysAll_DirectStreamScene.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DirectStream{


SceneParts scene_parts(int width, int height, bool chat, bool overlay){
    const StreamPanel::SceneLayout layout = StreamPanel::scene_layout(width, height, chat);
    SceneParts parts;
    parts.game = layout.game;
    parts.chat = chat ? layout.chat : QRect();
    parts.overlay = overlay ? layout.overlay : QRect();
    return parts;
}



//  ---------------------------------------------------------------------
//  The status of the chat's game
//  ---------------------------------------------------------------------

namespace{

std::mutex g_source_lock;
uint64_t g_source_id = 0;
std::function<Twitch::StreamStatus()> g_source;

}

uint64_t add_overlay_source(std::function<Twitch::StreamStatus()> source){
    std::lock_guard<std::mutex> lg(g_source_lock);
    g_source = std::move(source);
    return ++g_source_id;
}
void remove_overlay_source(uint64_t id){
    std::lock_guard<std::mutex> lg(g_source_lock);
    if (id == g_source_id){
        g_source = nullptr;
    }
}
bool overlay_status(Twitch::StreamStatus& out){
    std::lock_guard<std::mutex> lg(g_source_lock);
    if (!g_source){
        return false;
    }
    out = g_source();
    return true;
}



//  ---------------------------------------------------------------------
//  The overlay card
//  ---------------------------------------------------------------------

namespace{

QString clock_text(int64_t ms){
    const int64_t seconds = std::max<int64_t>(0, (ms + 999) / 1000);
    return QString("%1:%2").arg(seconds / 60).arg(seconds % 60, 2, 10, QChar('0'));
}

QString text_of(const std::string& text){
    QString out = QString::fromStdString(text);
    for (QChar& c : out){
        if (c.unicode() < 0x20 || c.unicode() == 0x7f){
            c = QChar(' ');
        }
    }
    return out;
}

QFont font_of(double pixels, int weight, bool italic = false){
    QFont font("Segoe UI");
    font.setStyleHint(QFont::SansSerif);
    font.setPixelSize(std::max(1, (int)std::lround(pixels)));
    font.setWeight((QFont::Weight)weight);
    font.setItalic(italic);
    return font;
}

int wrapped_height(const QFont& font, int width, const QString& text){
    if (text.isEmpty()){
        return 0;
    }
    const QFontMetrics metrics(font);
    return metrics.boundingRect(QRect(0, 0, std::max(1, width), 100000), Qt::TextWordWrap | Qt::TextWrapAnywhere, text).height();
}

}

QImage draw_progress(const StoryProgress& p, const QSize& size){
    QImage image(size.expandedTo(QSize(1, 1)), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    if (!p.running || size.width() < 8 || size.height() < 8){
        return image;
    }
    const double k = std::min(size.width() / 600.0, size.height() / 300.0);
    const auto px = [k](double value){
        return std::max(1, (int)std::lround(value * k));
    };
    const QColor accent(0x91, 0x46, 0xff);

    //  The texts (in English: the stream's language).
    const QString title = text_of(p.game);
    QString part = text_of(p.part);
    if (p.part_count > 0){
        part = QString("Part %1 of %2: %3").arg(p.part_number).arg(p.part_count).arg(part);
    }
    if (p.chapter > 0){
        part = QString("Chapter %1 \u00b7 %2").arg(p.chapter).arg(part);
    }
    const QString doing = p.doing.empty() ? QString()
        : p.step_count > 0 ? QString("Step %1 of %2: %3").arg(p.step).arg(p.step_count).arg(text_of(p.doing))
        : text_of(p.doing);
    size_t had = 0;
    for (bool b : p.badges_had){
        had += b ? 1 : 0;
    }
    const QString badges = p.badges.empty() ? QString() : QString("Badges: %1 of %2").arg(had).arg(p.badges.size());
    const QString note = text_of(p.note);

    const QFont phase_font = font_of(13 * k, QFont::Bold);
    const QFont title_font = font_of(20 * k, QFont::DemiBold);
    const QFont small_font = font_of(15 * k, QFont::Normal);

    const int pad_x = px(18);
    const int pad_y = px(14);
    const int border = px(6);
    const int left = px(24);
    const int width = std::max(px(120), std::min(size.width() - 2 * left, px(560)));
    const int inner = width - 2 * pad_x - border;
    const QString phase = "AUTO PLAY";
    const QFontMetrics phase_metrics(phase_font);
    const int pill_h = phase_metrics.height() + px(6);
    const int pill_w = phase_metrics.horizontalAdvance(phase) + px(18);
    std::vector<std::pair<QString, const QFont*>> lines;
    lines.emplace_back(title, &title_font);
    lines.emplace_back(part, &small_font);
    lines.emplace_back(doing, &small_font);
    lines.emplace_back(badges, &small_font);
    lines.emplace_back(note, &small_font);
    int height = pad_y + pill_h;
    for (const auto& line : lines){
        const int h = wrapped_height(*line.second, inner, line.first);
        if (h > 0){
            height += px(6) + h;
        }
    }
    height = std::min(height + pad_y, size.height());
    const QRect card(left, std::max(0, (size.height() - height) / 2), width, height);

    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    QPainterPath shape;
    shape.addRoundedRect(QRectF(card), px(14), px(14));
    painter.setClipPath(shape);
    painter.fillRect(card, QColor(20, 16, 32, 209));
    painter.fillRect(QRect(card.left(), card.top(), border, card.height()), accent);
    const int x = card.left() + border + pad_x;
    int y = card.top() + pad_y;
    const QRect pill(x, y, pill_w, pill_h);
    painter.setPen(Qt::NoPen);
    painter.setBrush(accent);
    painter.drawRoundedRect(pill, pill_h / 2.0, pill_h / 2.0);
    painter.setPen(Qt::white);
    painter.setFont(phase_font);
    painter.drawText(pill, Qt::AlignCenter, phase);
    y += pill_h;
    for (const auto& line : lines){
        const int h = wrapped_height(*line.second, inner, line.first);
        if (h <= 0){
            continue;
        }
        y += px(6);
        painter.setFont(*line.second);
        painter.setPen(line.second == &title_font ? QColor(Qt::white) : QColor(220, 214, 240));
        painter.drawText(QRect(x, y, inner, h), Qt::AlignLeft | Qt::TextWordWrap | Qt::TextWrapAnywhere, line.first);
        y += h;
    }
    return image;
}

QImage draw_overlay(const Twitch::StreamStatus& s, const QSize& size){
    QImage image(size.expandedTo(QSize(1, 1)), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    if (size.width() < 8 || size.height() < 8){
        return image;
    }
    using Twitch::Phase;
    const double k = std::min(size.width() / 600.0, size.height() / 300.0);
    const auto px = [k](double value){
        return std::max(1, (int)std::lround(value * k));
    };

    const bool voting = s.phase == Phase::VOTING;
    const bool detour = s.phase == Phase::DEVIATION;
    const bool returning = s.phase == Phase::RETURNING;
    const bool cooldown = s.phase == Phase::COOLDOWN;
    const bool auto_play = s.phase == Phase::AUTO_PLAY;

    const QColor accent = voting ? QColor(0xf5, 0xb4, 0x00)
        : detour ? QColor(0x00, 0xc2, 0x7a)
        : returning ? QColor(0x5a, 0xa9, 0xff)
        : QColor(0x91, 0x46, 0xff);
    const QColor on_accent = voting ? QColor(0x20, 0x1a, 0x00)
        : detour ? QColor(0x00, 0x25, 0x15)
        : returning ? QColor(0x00, 0x1a, 0x33)
        : QColor(Qt::white);

    //  The texts, as the page /overlay has them (in English: the stream's language).
    const QString phase = s.rescue && (voting || detour) ? "RESCUE MISSION"
        : voting ? "CHAT VOTES"
        : detour ? "CHAT DETOUR"
        : returning ? "BACK TO THE PATH"
        : "AUTO PLAY";
    const QString timer = voting || detour ? clock_text(s.remaining_ms) : QString();
    const QString title = text_of(detour || returning ? s.deviation : s.game);
    const QString by = (detour || returning) && !s.deviation_by.empty() ? "by " + text_of(s.deviation_by) : QString();
    const QString thought = detour && !s.thought.empty() ? QString("“%1”").arg(text_of(s.thought)) : QString();
    const QString bets = detour && s.bets
        ? QString("Will Claude make it in time? !bet yes 10 or !bet no 10   (yes %1 · no %2 coins)").arg(s.bets_yes).arg(s.bets_no)
        : QString();
    const QString note = returning || cooldown ? text_of(s.note) : QString();
    QString hint;
    if (auto_play){
        hint = "Spotted something special? Type !detour <idea>";
    }else if (cooldown){
        hint = "Next detour in " + clock_text(s.cooldown_ms);
    }else if (voting){
        hint = s.rescue
            ? "The auto play is stuck at " + text_of(s.rescue_what) + ". Give Claude a tip: !tip <idea>"
            : QString("Vote with !1 !2 !3");
    }
    QStringList choices;
    size_t most = 1;
    if (voting){
        for (size_t c = 0; c < s.choices.size(); c++){
            const Twitch::Choice& choice = s.choices[c];
            most = std::max(most, choice.votes);
            QString line = QString("!%1  %2").arg(c + 1).arg(text_of(choice.idea));
            if (choice.minutes > 0){
                line += QString("  · %1 min").arg(choice.minutes);
            }
            line += QString("  (%1)").arg(choice.votes);
            choices << line;
        }
    }
    const QString alarm = s.alarm
        ? QString("SHINY ALARM: %1!  %2").arg(text_of(s.alarm_what), clock_text(s.alarm_ms))
        : QString();
    const QString alarm_votes = s.alarm
        ? QString("!go %1   !ignore %2").arg(s.alarm_go).arg(s.alarm_ignore)
        : QString();

    const QFont phase_font = font_of(13 * k, QFont::Bold);
    const QFont timer_font = font_of(30 * k, QFont::ExtraBold);
    const QFont title_font = font_of(20 * k, QFont::DemiBold);
    const QFont small_font = font_of(14 * k, QFont::Normal);
    const QFont thought_font = font_of(16 * k, QFont::Normal, true);
    const QFont line_font = font_of(16 * k, QFont::Normal);
    const QFont bets_font = font_of(15 * k, QFont::DemiBold);
    const QFont alarm_font = font_of(20 * k, QFont::ExtraBold);
    const QFont alarm_small = font_of(15 * k, QFont::DemiBold);

    //  The width: as wide as the longest line wants, 340 to 560.
    const int pad_x = px(18);
    const int pad_y = px(14);
    const int border = px(6);
    int natural = 0;
    const auto want = [&](const QFont& font, const QString& text, int extra){
        if (!text.isEmpty()){
            natural = std::max(natural, QFontMetrics(font).horizontalAdvance(text) + extra);
        }
    };
    want(title_font, title, 0);
    want(small_font, note, 0);
    want(small_font, hint, 0);
    want(thought_font, thought, px(20));
    want(bets_font, bets, px(20));
    want(alarm_font, alarm, 0);
    for (const QString& line : choices){
        want(line_font, line, px(20));
    }
    const int left = px(24);
    const int most_width = std::max(px(120), size.width() - 2 * left);
    const int width = std::min(most_width, std::clamp(natural + 2 * pad_x + border, px(340), px(560)));
    const int inner = width - 2 * pad_x - border;

    //  The heights.
    const QFontMetrics phase_metrics(phase_font);
    const int pill_h = phase_metrics.height() + px(6);
    const int pill_w = phase_metrics.horizontalAdvance(phase) + px(18);
    const int top_h = std::max(pill_h, QFontMetrics(timer_font).height());
    const int alarm_h = alarm.isEmpty() ? 0
        : px(10) + QFontMetrics(alarm_font).height() + QFontMetrics(alarm_small).height() + px(10);
    const int title_h = wrapped_height(title_font, inner, title);
    const int by_h = wrapped_height(small_font, inner, by);
    const int thought_h = thought.isEmpty() ? 0 : wrapped_height(thought_font, inner - px(20), thought) + px(12);
    const int bets_h = bets.isEmpty() ? 0 : wrapped_height(bets_font, inner - px(20), bets) + px(10);
    std::vector<int> choice_h;
    for (const QString& line : choices){
        choice_h.push_back(wrapped_height(line_font, inner - px(20), line) + px(10));
    }
    const int note_h = wrapped_height(small_font, inner, note);
    const int hint_h = wrapped_height(small_font, inner, hint);

    int height = pad_y + alarm_h + top_h;
    if (title_h > 0) height += px(8) + title_h;
    if (by_h > 0) height += px(2) + by_h;
    if (thought_h > 0) height += px(8) + thought_h;
    if (bets_h > 0) height += px(8) + bets_h;
    if (!choice_h.empty()){
        height += px(5);
        for (int h : choice_h){
            height += px(5) + h;
        }
    }
    if (note_h > 0) height += px(8) + note_h;
    if (hint_h > 0) height += px(8) + hint_h;
    height += pad_y;

    const int bottom = size.height() - px(24);
    const QRect card(left, std::max(0, bottom - height), width, height);

    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    QPainterPath shape;
    shape.addRoundedRect(QRectF(card), px(14), px(14));
    painter.setClipPath(shape);
    painter.fillRect(card, QColor(20, 16, 32, 209));
    painter.fillRect(QRect(card.left(), card.top(), border, card.height()), accent);

    const int x = card.left() + border + pad_x;
    int y = card.top();
    if (alarm_h > 0){
        //  Flashes twice a second, as the page does.
        const bool bright = (QDateTime::currentMSecsSinceEpoch() / 250) % 2 == 0;
        QLinearGradient gradient(card.left(), 0, card.right(), 0);
        gradient.setColorAt(0, bright ? QColor(0xff, 0x6a, 0x9c) : QColor(0xff, 0x3d, 0x7f));
        gradient.setColorAt(0.5, bright ? QColor(0xff, 0xe2, 0x7a) : QColor(0xff, 0xd2, 0x3f));
        gradient.setColorAt(1, bright ? QColor(0x7a, 0xe4, 0xff) : QColor(0x3d, 0xd6, 0xff));
        painter.fillRect(QRect(card.left(), y, card.width(), alarm_h), gradient);
        painter.setPen(QColor(0x1a, 0x10, 0x20));
        painter.setFont(alarm_font);
        const int alarm_line = QFontMetrics(alarm_font).height();
        painter.drawText(QRect(x, y + px(10), inner, alarm_line), Qt::AlignLeft | Qt::AlignVCenter, alarm);
        painter.setFont(alarm_small);
        painter.drawText(QRect(x, y + px(10) + alarm_line, inner, QFontMetrics(alarm_small).height()), Qt::AlignLeft | Qt::AlignVCenter, alarm_votes);
        y += alarm_h;
    }
    y += pad_y;

    //  The phase and the timer.
    {
        const QRect pill(x, y + (top_h - pill_h) / 2, pill_w, pill_h);
        painter.setPen(Qt::NoPen);
        painter.setBrush(accent);
        painter.drawRoundedRect(pill, pill_h / 2.0, pill_h / 2.0);
        painter.setPen(on_accent);
        painter.setFont(phase_font);
        painter.drawText(pill, Qt::AlignCenter, phase);
        if (!timer.isEmpty()){
            painter.setPen(Qt::white);
            painter.setFont(timer_font);
            painter.drawText(QRect(x, y, inner, top_h), Qt::AlignRight | Qt::AlignVCenter, timer);
        }
        y += top_h;
    }
    const auto text_block = [&](const QFont& font, const QColor& color, const QString& text, int h, int gap){
        if (h <= 0){
            return;
        }
        y += gap;
        painter.setPen(color);
        painter.setFont(font);
        painter.drawText(QRect(x, y, inner, h), Qt::TextWordWrap | Qt::TextWrapAnywhere, text);
        y += h;
    };
    const auto boxed = [&](const QFont& font, const QColor& back, const QString& text, int h, int pad_v){
        if (h <= 0){
            return;
        }
        y += px(8);
        painter.setPen(Qt::NoPen);
        painter.setBrush(back);
        painter.drawRoundedRect(QRect(x, y, inner, h), px(8), px(8));
        painter.setPen(Qt::white);
        painter.setFont(font);
        painter.drawText(QRect(x + px(10), y + pad_v, inner - px(20), h - 2 * pad_v), Qt::TextWordWrap | Qt::TextWrapAnywhere, text);
        y += h;
    };
    text_block(title_font, Qt::white, title, title_h, px(8));
    text_block(small_font, QColor(255, 255, 255, 191), by, by_h, px(2));
    boxed(thought_font, QColor(255, 255, 255, 20), thought, thought_h, px(6));
    boxed(bets_font, QColor(255, 210, 63, 46), bets, bets_h, px(5));
    if (!choice_h.empty()){
        y += px(5);
        for (size_t c = 0; c < (size_t)choices.size(); c++){
            y += px(5);
            const QRect row(x, y, inner, choice_h[c]);
            QPainterPath row_shape;
            row_shape.addRoundedRect(QRectF(row), px(8), px(8));
            painter.save();
            painter.setClipPath(row_shape, Qt::IntersectClip);
            painter.fillRect(row, QColor(255, 255, 255, 20));
            const int bar = (int)((int64_t)inner * (int64_t)s.choices[c].votes / (int64_t)most);
            painter.fillRect(QRect(x, y, bar, choice_h[c]), QColor(245, 180, 0, 89));
            painter.restore();
            painter.setPen(Qt::white);
            painter.setFont(line_font);
            painter.drawText(row.adjusted(px(10), px(5), -px(10), -px(5)), Qt::TextWordWrap | Qt::TextWrapAnywhere, choices[c]);
            y += choice_h[c];
        }
    }
    text_block(small_font, QColor(255, 255, 255, 217), note, note_h, px(8));
    text_block(small_font, QColor(255, 255, 255, 217), hint, hint_h, px(8));
    return image;
}



//  ---------------------------------------------------------------------
//  The chat column
//  ---------------------------------------------------------------------

namespace{

//  A name without a color of its own gets one of Twitch's.
QColor name_color(const std::string& tag, const std::string& login){
    QColor color = QColor::fromString(QString::fromStdString(tag));
    if (!color.isValid()){
        static const QRgb DEFAULTS[] = {
            0xFF0000, 0x0000FF, 0x008000, 0xB22222, 0xFF7F50, 0x9ACD32, 0xFF4500, 0x2E8B57,
            0xDAA520, 0xD2691E, 0x5F9EA0, 0x1E90FF, 0xFF69B4, 0x8A2BE2, 0x00FF7F,
        };
        size_t hash = 0;
        for (char c : login){
            hash = hash * 31 + (unsigned char)c;
        }
        color = QColor(DEFAULTS[hash % (sizeof(DEFAULTS) / sizeof(DEFAULTS[0]))]);
    }
    //  Readable on the dark column.
    int h, s, l;
    color.getHsl(&h, &s, &l);
    if (l < 140){
        color = QColor::fromHsl(std::max(h, 0), s, 140);
    }
    return color;
}

}

QImage draw_chat(const std::vector<ChatLine>& lines, const QString& channel, bool connected, const QSize& size){
    QImage image(size.expandedTo(QSize(1, 1)), QImage::Format_ARGB32_Premultiplied);
    image.fill(QColor(0x18, 0x18, 0x1b));
    if (size.width() < 16 || size.height() < 16){
        return image;
    }
    const double k = size.height() / 1080.0;
    const int pad = std::max(4, (int)std::lround(16 * k));
    const QFont font = font_of(std::max(10.0, 21 * k), QFont::Normal);
    QFont bold = font;
    bold.setWeight(QFont::Bold);
    const QFontMetrics metrics(font);

    QPainter painter(&image);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    //  The head: "Chat" and the channel.
    const int head = metrics.height() * 2;
    painter.fillRect(QRect(0, 0, size.width(), head), QColor(0x0e, 0x0e, 0x10));
    painter.fillRect(QRect(0, head - 1, size.width(), 1), QColor(0x2f, 0x2f, 0x35));
    painter.setFont(bold);
    painter.setPen(QColor(0xef, 0xef, 0xf1));
    const QString title = channel.isEmpty() ? QString("Chat") : "Chat · #" + channel;
    painter.drawText(QRect(pad, 0, size.width() - 2 * pad, head), Qt::AlignLeft | Qt::AlignVCenter,
        QFontMetrics(bold).elidedText(title, Qt::ElideRight, size.width() - 2 * pad));

    const int width = size.width() - 2 * pad;
    int bottom = size.height() - pad;
    if (lines.empty()){
        painter.setFont(font);
        painter.setPen(QColor(0xad, 0xad, 0xb8));
        painter.drawText(QRect(pad, head + pad, width, size.height() - head - 2 * pad), Qt::AlignLeft | Qt::AlignBottom | Qt::TextWordWrap,
            connected ? QString("Welcome to the chat! Type !help to see how to play along.") : QString("Connecting to the chat..."));
        return image;
    }

    painter.setClipRect(QRect(0, head, size.width(), size.height() - head));
    for (size_t c = lines.size(); c-- > 0 && bottom > head;){
        const ChatLine& line = lines[c];
        const QString full = line.name + ": " + line.text;
        QTextLayout layout(full, font);
        QTextLayout::FormatRange name_range;
        name_range.start = 0;
        name_range.length = (int)line.name.size() + 1;
        name_range.format.setFont(bold);
        name_range.format.setForeground(line.color);
        QTextLayout::FormatRange text_range;
        text_range.start = name_range.length;
        text_range.length = (int)full.size() - name_range.length;
        text_range.format.setForeground(QColor(0xef, 0xef, 0xf1));
        layout.setFormats({name_range, text_range});
        QTextOption option;
        option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        layout.setTextOption(option);
        layout.beginLayout();
        double height = 0;
        while (true){
            QTextLine text_line = layout.createLine();
            if (!text_line.isValid()){
                break;
            }
            text_line.setLineWidth(width);
            text_line.setPosition(QPointF(0, height));
            height += text_line.height();
        }
        layout.endLayout();
        const int h = (int)std::ceil(height);
        bottom -= h;
        layout.draw(&painter, QPointF(pad, bottom));
        bottom -= std::max(2, (int)std::lround(8 * k));
    }
    return image;
}



//  ---------------------------------------------------------------------
//  Reading the chat
//  ---------------------------------------------------------------------

namespace{

const size_t CHAT_KEPT = 60;

std::string lower_text(std::string text){
    for (char& c : text){
        if (c >= 'A' && c <= 'Z'){
            c = (char)(c - 'A' + 'a');
        }
    }
    return text;
}

}

ChatReader::~ChatReader(){
    stop();
}

void ChatReader::start(const std::string& channel){
    std::string name = lower_text(channel);
    while (!name.empty() && (name[0] == '#' || name[0] == ' ')){
        name.erase(0, 1);
    }
    while (!name.empty() && name.back() == ' '){
        name.pop_back();
    }
    if (name.empty()){
        stop();
        return;
    }
    if (m_thread.joinable() && this->channel() == name){
        return;
    }
    stop();
    {
        std::lock_guard<std::mutex> lg(m_lock);
        m_channel = name;
        m_lines.clear();
    }
    m_serial++;
    m_stop.store(false);
    m_thread = std::thread([this, name]{
        run(name);
    });
}

void ChatReader::stop(){
    m_stop.store(true);
    if (m_thread.joinable()){
        m_thread.join();
    }
    m_connected.store(false);
}

std::vector<ChatLine> ChatReader::lines(uint64_t& serial) const{
    std::lock_guard<std::mutex> lg(m_lock);
    serial = m_serial.load();
    return m_lines;
}
std::string ChatReader::channel() const{
    std::lock_guard<std::mutex> lg(m_lock);
    return m_channel;
}

bool ChatReader::handle(const std::string& raw, std::string* answer, bool* again){
    Twitch::IrcLine line;
    if (!Twitch::parse_irc_line(raw, line)){
        return false;
    }
    const auto tag = [&](const char* name) -> std::string{
        const auto iter = line.tags.find(name);
        return iter == line.tags.end() ? std::string() : iter->second;
    };
    if (line.command == "PING"){
        if (answer != nullptr){
            *answer = "PONG :" + (line.params.empty() ? std::string("tmi.twitch.tv") : line.params.back());
        }
        return false;
    }
    if (line.command == "RECONNECT"){
        if (again != nullptr){
            *again = true;
        }
        return false;
    }
    if (line.command == "ROOMSTATE" || line.command == "001"){
        m_connected.store(true);
        return false;
    }
    if (line.command == "CLEARCHAT"){
        //  A timeout or a ban: that viewer's lines go. Without a name: all.
        std::lock_guard<std::mutex> lg(m_lock);
        if (line.params.size() >= 2){
            const std::string login = lower_text(line.params[1]);
            m_lines.erase(std::remove_if(m_lines.begin(), m_lines.end(), [&](const ChatLine& item){
                return item.login == login;
            }), m_lines.end());
        }else{
            m_lines.clear();
        }
        m_serial++;
        return true;
    }
    if (line.command == "CLEARMSG"){
        const std::string id = tag("target-msg-id");
        if (id.empty()){
            return false;
        }
        std::lock_guard<std::mutex> lg(m_lock);
        m_lines.erase(std::remove_if(m_lines.begin(), m_lines.end(), [&](const ChatLine& item){
            return item.id == id;
        }), m_lines.end());
        m_serial++;
        return true;
    }
    Twitch::ChatMessage message;
    if (!Twitch::chat_message_of(line, message) || message.text.empty()){
        return false;
    }
    ChatLine out;
    out.id = tag("id");
    out.login = message.login;
    out.name = text_of(message.name);
    out.text = text_of(message.text);
    out.color = name_color(tag("color"), message.login);
    std::lock_guard<std::mutex> lg(m_lock);
    m_lines.emplace_back(std::move(out));
    if (m_lines.size() > CHAT_KEPT){
        m_lines.erase(m_lines.begin(), m_lines.begin() + (std::ptrdiff_t)(m_lines.size() - CHAT_KEPT));
    }
    m_serial++;
    return true;
}

void ChatReader::run(std::string name){
    std::mt19937 random(std::random_device{}());
    while (!m_stop.load()){
        {
            QSslSocket socket;
            const auto send = [&](const std::string& text){
                const std::string full = text + "\r\n";
                socket.write(full.data(), (qint64)full.size());
                socket.flush();
            };
            socket.connectToHostEncrypted("irc.chat.twitch.tv", 6697);
            //  In small steps, so that a stop does not wait for it.
            bool encrypted = false;
            for (int c = 0; c < 40 && !m_stop.load(); c++){
                if (socket.waitForEncrypted(250)){
                    encrypted = true;
                    break;
                }
                if (socket.state() == QAbstractSocket::UnconnectedState){
                    break;
                }
            }
            if (encrypted && !m_stop.load()){
                //  Read only: Twitch lets anyone read a channel's chat under such a name.
                send("CAP REQ :twitch.tv/tags twitch.tv/commands");
                send("NICK justinfan" + std::to_string(10000 + random() % 80000));
                send("JOIN #" + name);
                std::string buffer;
                bool again = false;
                while (!m_stop.load() && !again && socket.state() == QAbstractSocket::ConnectedState){
                    if (socket.bytesAvailable() == 0){
                        socket.waitForReadyRead(250);
                    }
                    buffer += socket.readAll().toStdString();
                    size_t start = 0;
                    while (true){
                        const size_t end = buffer.find('\n', start);
                        if (end == std::string::npos){
                            break;
                        }
                        std::string answer;
                        handle(buffer.substr(start, end - start), &answer, &again);
                        if (!answer.empty()){
                            send(answer);
                        }
                        start = end + 1;
                    }
                    buffer.erase(0, start);
                    if (buffer.size() > 64 * 1024){
                        buffer.clear();
                    }
                }
            }
            m_connected.store(false);
            socket.abort();
        }
        //  Again in a few seconds.
        for (int c = 0; c < 50 && !m_stop.load(); c++){
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
}



//  ---------------------------------------------------------------------
//  Laying a layer on NV12
//  ---------------------------------------------------------------------

//  BT.709, limited range, in 1/1024:
//    Y = 16  + ( 187 R + 629 G +  63 B) / 1024
//    U = 128 + (-103 R - 347 G + 450 B) / 1024
//    V = 128 + ( 450 R - 409 G -  41 B) / 1024
//  With premultiplied colors the layer's own part is that with 16 and 128
//  times its alpha; what is under it keeps (255 - alpha) / 255.

namespace{

inline uint8_t clamp_byte(int value){
    return (uint8_t)std::clamp(value, 0, 255);
}

}

void blend_nv12(
    const QImage& layer, int left, int top,
    uint8_t* luma, int luma_stride, uint8_t* chroma, int chroma_stride,
    int width, int height
){
    if (layer.isNull() || luma == nullptr || chroma == nullptr){
        return;
    }
    const QImage image = layer.format() == QImage::Format_ARGB32_Premultiplied
        ? layer
        : layer.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    left &= ~1;
    top &= ~1;
    //  The part of the layer that is on the picture (even, for the chroma).
    const int x0 = std::max(0, -left);
    const int y0 = std::max(0, -top);
    const int x1 = std::min(image.width(), width - left) & ~1;
    const int y1 = std::min(image.height(), height - top) & ~1;
    if (x1 <= x0 || y1 <= y0){
        return;
    }
    for (int y = y0; y < y1; y += 2){
        const QRgb* rows[2] = {
            reinterpret_cast<const QRgb*>(image.constScanLine(y)),
            reinterpret_cast<const QRgb*>(image.constScanLine(y + 1)),
        };
        uint8_t* outs[2] = {
            luma + (ptrdiff_t)(top + y) * luma_stride + left,
            luma + (ptrdiff_t)(top + y + 1) * luma_stride + left,
        };
        uint8_t* uv = chroma + (ptrdiff_t)((top + y) / 2) * chroma_stride + left;
        for (int x = x0; x < x1; x += 2){
            int sum_a = 0, sum_r = 0, sum_g = 0, sum_b = 0;
            for (int r = 0; r < 2; r++){
                for (int c = 0; c < 2; c++){
                    const QRgb pixel = rows[r][x + c];
                    const int a = qAlpha(pixel);
                    if (a == 0){
                        continue;
                    }
                    const int red = qRed(pixel);
                    const int green = qGreen(pixel);
                    const int blue = qBlue(pixel);
                    sum_a += a;
                    sum_r += red;
                    sum_g += green;
                    sum_b += blue;
                    uint8_t& out = outs[r][x + c];
                    const int own = ((187 * red + 629 * green + 63 * blue + 512) >> 10) + (16 * a + 127) / 255;
                    out = clamp_byte((out * (255 - a) + 127) / 255 + own);
                }
            }
            if (sum_a == 0){
                continue;
            }
            //  The average of the four.
            const int a = (sum_a + 2) / 4;
            const int red = (sum_r + 2) / 4;
            const int green = (sum_g + 2) / 4;
            const int blue = (sum_b + 2) / 4;
            const int own_u = ((-103 * red - 347 * green + 450 * blue) / 1024) + (128 * a + 127) / 255;
            const int own_v = ((450 * red - 409 * green - 41 * blue) / 1024) + (128 * a + 127) / 255;
            uint8_t& u = uv[x];
            uint8_t& v = uv[x + 1];
            u = clamp_byte((u * (255 - a) + 127) / 255 + own_u);
            v = clamp_byte((v * (255 - a) + 127) / 255 + own_v);
        }
    }
}

void fill_nv12(
    const QRect& area, const QColor& color,
    uint8_t* luma, int luma_stride, uint8_t* chroma, int chroma_stride,
    int width, int height
){
    if (luma == nullptr || chroma == nullptr){
        return;
    }
    const int x0 = std::max(0, area.left()) & ~1;
    const int y0 = std::max(0, area.top()) & ~1;
    const int x1 = std::min(width, area.left() + area.width()) & ~1;
    const int y1 = std::min(height, area.top() + area.height()) & ~1;
    if (x1 <= x0 || y1 <= y0){
        return;
    }
    const int red = color.red();
    const int green = color.green();
    const int blue = color.blue();
    const uint8_t y_value = clamp_byte(16 + ((187 * red + 629 * green + 63 * blue + 512) >> 10));
    const uint8_t u_value = clamp_byte(128 + (-103 * red - 347 * green + 450 * blue) / 1024);
    const uint8_t v_value = clamp_byte(128 + (450 * red - 409 * green - 41 * blue) / 1024);
    for (int y = y0; y < y1; y++){
        std::memset(luma + (ptrdiff_t)y * luma_stride + x0, y_value, (size_t)(x1 - x0));
    }
    for (int y = y0 / 2; y < y1 / 2; y++){
        uint8_t* row = chroma + (ptrdiff_t)y * chroma_stride;
        for (int x = x0; x < x1; x += 2){
            row[x] = u_value;
            row[x + 1] = v_value;
        }
    }
}



//  ---------------------------------------------------------------------
//  The checks
//  ---------------------------------------------------------------------

int run_scene_self_check(QString& log){
    int failed = 0;
    const auto check = [&](bool ok, const char* what){
        if (!ok){
            failed++;
            log += QString("    FAILED: %1\n").arg(what);
        }
    };

    //  Where the parts go.
    {
        const SceneParts plain = scene_parts(1280, 720, false, true);
        check(plain.game == QRect(0, 0, 1280, 720), "without the chat the game fills the picture");
        check(plain.chat.isEmpty(), "without the chat no column");
        check(!plain.overlay.isEmpty() && QRect(0, 0, 1280, 720).contains(plain.overlay), "the overlay is on the picture");
        const SceneParts chat = scene_parts(1280, 720, true, false);
        check(!chat.chat.isEmpty() && chat.chat.right() == 1279, "the chat is a column on the right");
        check(!chat.game.intersects(chat.chat), "the game and the chat do not overlap");
        check(chat.overlay.isEmpty(), "no overlay when it is off");
    }

    //  Laying layers on NV12.
    {
        const int w = 8, h = 4;
        std::vector<uint8_t> y_plane((size_t)(w * h), 16);
        std::vector<uint8_t> uv_plane((size_t)(w * h / 2), 128);
        QImage white(4, 2, QImage::Format_ARGB32_Premultiplied);
        white.fill(Qt::white);
        blend_nv12(white, 2, 2, y_plane.data(), w, uv_plane.data(), w, w, h);
        check(y_plane[(size_t)(2 * w + 2)] == 235 && y_plane[(size_t)(3 * w + 5)] == 235, "white over black is white (235)");
        check(y_plane[(size_t)(2 * w + 1)] == 16 && y_plane[0] == 16, "next to the layer nothing changes");
        check(std::abs((int)uv_plane[(size_t)(1 * w + 2)] - 128) <= 1, "white has no color");

        QImage clear(4, 2, QImage::Format_ARGB32_Premultiplied);
        clear.fill(Qt::transparent);
        blend_nv12(clear, 0, 0, y_plane.data(), w, uv_plane.data(), w, w, h);
        check(y_plane[0] == 16, "a transparent layer changes nothing");

        QImage half(2, 2, QImage::Format_ARGB32_Premultiplied);
        half.fill(QColor(255, 255, 255, 128));
        blend_nv12(half, 0, 0, y_plane.data(), w, uv_plane.data(), w, w, h);
        check(std::abs((int)y_plane[0] - 126) <= 2, "half white over black is grey");

        //  Partly outside the picture: no write outside it.
        QImage big(16, 16, QImage::Format_ARGB32_Premultiplied);
        big.fill(Qt::white);
        blend_nv12(big, 6, 2, y_plane.data(), w, uv_plane.data(), w, w, h);
        check(y_plane[(size_t)(3 * w + 7)] == 235, "a layer partly outside is cut");

        fill_nv12(QRect(0, 0, 2, 2), QColor(255, 0, 0), y_plane.data(), w, uv_plane.data(), w, w, h);
        check(std::abs((int)y_plane[0] - 63) <= 1 && uv_plane[1] > 200, "red is red (BT.709)");
    }

    //  The overlay: a card at the bottom left of its box, nothing at the top right.
    {
        Twitch::StreamStatus status;
        status.phase = Twitch::Phase::VOTING;
        status.game = "Pokemon FireRed: AutoStory";
        status.remaining_ms = 42000;
        Twitch::Choice a;
        a.idea = "catch a Pikachu";
        a.by = "ash";
        a.votes = 3;
        status.choices.push_back(a);
        const QImage card = draw_overlay(status, QSize(400, 200));
        check(card.size() == QSize(400, 200), "the overlay has its size");
        check(qAlpha(card.pixel(30, 170)) > 150, "the overlay draws its card");
        check(qAlpha(card.pixel(395, 5)) == 0, "the overlay is transparent around its card");
        status.alarm = true;
        status.alarm_what = "a shiny Pidgey";
        check(!draw_overlay(status, QSize(400, 200)).isNull(), "the overlay draws the shiny alarm");
        check(!draw_overlay(status, QSize(4, 4)).isNull(), "a tiny overlay does not fail");
    }
    //  Without the chat: where the story is.
    {
        StoryProgress progress;
        check(qAlpha(draw_progress(progress, QSize(400, 200)).pixel(30, 100)) == 0, "no story: the progress card is empty");
        progress.running = true;
        progress.game = "Pokemon FireRed: AutoStory";
        progress.chapter = 8;
        progress.part = "Grind for Giovanni";
        progress.part_number = 80;
        progress.part_count = 120;
        progress.step = 2;
        progress.step_count = 5;
        progress.doing = "Grind: Pokemon Mansion";
        progress.badges = {"Boulder", "Cascade"};
        progress.badges_had = {true, false};
        const QImage card = draw_progress(progress, QSize(400, 200));
        check(card.size() == QSize(400, 200) && qAlpha(card.pixel(30, 100)) > 150, "the progress card is drawn");
        check(qAlpha(card.pixel(395, 5)) == 0, "the progress card is transparent around it");
        check(!draw_progress(progress, QSize(4, 4)).isNull(), "a tiny progress card does not fail");
    }

    //  The chat: what Twitch sends, and what a moderator removes.
    {
        ChatReader reader;
        std::string answer;
        reader.handle("PING :tmi.twitch.tv", &answer);
        check(answer == "PONG :tmi.twitch.tv", "the chat answers PING");
        check(reader.handle("@color=#1E90FF;display-name=Ash;id=m1 :ash!ash@ash.tmi.twitch.tv PRIVMSG #aiplaysall :hello there"),
            "a message comes in");
        check(reader.handle("@display-name=Misty;id=m2 :misty!misty@misty.tmi.twitch.tv PRIVMSG #aiplaysall :!detour fish"),
            "a second message comes in");
        uint64_t serial = 0;
        std::vector<ChatLine> lines = reader.lines(serial);
        check(lines.size() == 2 && lines[0].name == "Ash" && lines[0].text == "hello there", "the chat keeps name and text");
        check(lines.size() == 2 && lines[1].color.isValid(), "a name without a color gets one");
        reader.handle("@target-msg-id=m1 :tmi.twitch.tv CLEARMSG #aiplaysall :hello there");
        lines = reader.lines(serial);
        check(lines.size() == 1 && lines[0].name == "Misty", "a deleted message leaves the column");
        reader.handle(":tmi.twitch.tv CLEARCHAT #aiplaysall :misty");
        lines = reader.lines(serial);
        check(lines.empty(), "a timeout removes the viewer's lines");
        bool again = false;
        reader.handle(":tmi.twitch.tv RECONNECT", nullptr, &again);
        check(again, "RECONNECT asks to connect again");

        ChatLine line;
        line.name = "Ash";
        line.text = "a long line that has to wrap a few times in the narrow column of the chat";
        line.color = QColor(0x1e, 0x90, 0xff);
        const QImage column = draw_chat({line}, "aiplaysall", true, QSize(320, 720));
        check(column.size() == QSize(320, 720), "the chat column has its size");
        check(!draw_chat({}, "aiplaysall", false, QSize(320, 720)).isNull(), "an empty chat column is drawn");
    }

    return failed;
}



}
}
}
