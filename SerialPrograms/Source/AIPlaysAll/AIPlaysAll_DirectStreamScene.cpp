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
#include <thread>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFont>
#include <QFontMetrics>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QSaveFile>
#include <QSslSocket>
#include <QTextLayout>
#include "Common/Cpp/CpuId/CpuId.h"
#include "AIPlaysAll_Commentary.h"
#include "AIPlaysAll_StreamPixels_x64_AVX2.h"
#include "AIPlaysAll_DirectStreamScene.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DirectStream{


int chat_head_height(double scale){
    return std::max(12, (int)std::lround(34 * scale)) & ~1;
}

SceneParts scene_parts(int width, int height, bool chat, bool overlay){
    width = std::max(width, 16);
    height = std::max(height, 16);
    SceneParts parts;
    //  The text grows with the picture, but no more than its width allows:
    //  on a picture that is high for its width (1280 x 1024, 4:3) the
    //  column is as narrow as at 720p, and text for 1024 lines would wrap
    //  at every word and run off the card (13 December 2026).
    parts.scale = std::min(height / 720.0, width / 1280.0);
    const int margin = std::max(2, (int)std::lround(8 * parts.scale)) & ~1;
    if (!chat){
        //  The game fills the picture; the card in its top right corner.
        parts.game = QRect(0, 0, width, height);
        if (overlay){
            const int box = std::max(16, (int)std::lround(width * 0.26)) & ~1;
            parts.overlay = QRect(width - box - 2 * margin, 2 * margin, box, height * 6 / 10);
        }
        return parts;
    }
    //  A column on the right: the cards at its top, the chat under them
    //  (draw_chat() keeps its lines under the cards). The game gets all the rest,
    //  as high as the picture (its black edges are cut off by the stream).
    const int column = std::clamp((int)std::lround(width * 0.24), std::min(240, width / 3), width / 3) & ~1;
    parts.chat = QRect(width - column, 0, column, height);
    parts.game = QRect(0, 0, width - column, height);
    if (overlay){
        const int top = chat_head_height(parts.scale) + margin;
        parts.overlay = QRect(parts.chat.x() + margin, top, column - 2 * margin, std::max(16, height * 2 / 3 - top));
    }
    return parts;
}


//  ---------------------------------------------------------------------
//  The black edges of the game
//  ---------------------------------------------------------------------

QRect content_area(int width, int height, const std::function<bool(int x, int y)>& dark){
    const QRect all(0, 0, std::max(0, width), std::max(0, height));
    if (width < 16 || height < 16){
        return all;
    }
    //  A line is black when all of 64 points on it are.
    const int samples = 64;
    const auto column_dark = [&](int x){
        for (int c = 0; c < samples; c++){
            if (!dark(x, (int)((int64_t)c * (height - 1) / (samples - 1)))){
                return false;
            }
        }
        return true;
    };
    const auto row_dark = [&](int y){
        for (int c = 0; c < samples; c++){
            if (!dark((int)((int64_t)c * (width - 1) / (samples - 1)), y)){
                return false;
            }
        }
        return true;
    };
    int left = 0;
    while (left < width && column_dark(left)){
        left++;
    }
    if (left >= width){
        return QRect();     //  all black
    }
    int right = width - 1;
    while (right > left && column_dark(right)){
        right--;
    }
    int top = 0;
    while (top < height && row_dark(top)){
        top++;
    }
    int bottom = height - 1;
    while (bottom > top && row_dark(bottom)){
        bottom--;
    }
    left &= ~1;
    top &= ~1;
    const int w = (right + 1 - left) & ~1;
    const int h = (bottom + 1 - top) & ~1;
    return QRect(left, top, w, h);
}

QRect ContentCrop::update(int width, int height, const QRect& found){
    const QSize size(width, height);
    const QRect all(0, 0, width, height);
    if (size != m_size){
        m_size = size;
        m_used = all;
        m_game = QRect();
        m_seen = QRect();
        m_count = 0;
    }
    const int slack = std::max(4, std::min(width, height) / 100);
    const auto near_to = [slack](const QRect& a, const QRect& b){
        return std::abs(a.left() - b.left()) <= slack && std::abs(a.top() - b.top()) <= slack
            && std::abs(a.right() - b.right()) <= slack && std::abs(a.bottom() - b.bottom()) <= slack;
    };
    const QRect area = found.intersected(all);
    //  A black picture, or a bit of text on one, does not show where the
    //  edges of the game are: the cut stays as it is.
    const bool too_small = area.width() < width / 4 || area.height() < height / 4;
    if (area.isEmpty() || (too_small && m_used.contains(area))){
        return m_used;
    }
    const bool same = m_count > 0 && near_to(area, m_seen);
    m_count = same ? m_count + 1 : 1;
    m_seen = same ? m_seen.united(area) : area;
    //  More than the cut shows: at once.
    m_used = m_used.united(area);
    if (near_to(m_seen, m_used)){
        if (m_count >= STAYS && near_to(m_used, all)){
            //  The whole picture for a while (the HOME menu): the next game
            //  may be another one, with other edges.
            m_game = QRect();
        }else if (m_count >= STAYS){
            m_game = m_used;
        }
        if (m_count >= SLOW){
            m_used = m_seen;
        }
        return m_used;
    }
    //  Less than the cut shows. Part of the game that was cut out before is
    //  black (a dark cave), or a film scene has bars above and below: not the
    //  edges of the game, unless it stays so.
    const bool part_of_game = !m_game.isEmpty() && !near_to(area, m_game) && m_game.contains(area);
    const bool film = area.left() <= slack && area.right() >= width - 1 - slack;
    if (m_count >= (part_of_game || film ? SLOW : QUICK)){
        m_used = m_seen;
        m_game = m_seen;
        m_count = 0;
    }
    return m_used;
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

//  "just now", "12 min ago", "1 h 5 min ago".
QString ago_text(int64_t ms){
    const int64_t minutes = std::max<int64_t>(0, ms) / 60000;
    if (minutes < 1){
        return "just now";
    }
    if (minutes < 60){
        return QString("%1 min ago").arg(minutes);
    }
    return QString("%1 h %2 min ago").arg(minutes / 60).arg(minutes % 60);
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

//  "!detour" stays on one line: Qt may break a line after the "!" (a word
//  joiner, U+2060, after it says not to).
QString keep_commands(QString text){
    for (qsizetype index = text.size() - 1; index-- > 0;){
        if (text[index] == '!' && text[index + 1].isLetterOrNumber()){
            text.insert(index + 1, QChar(0x2060));
        }
    }
    return text;
}

int wrapped_height(const QFont& font, int width, const QString& text){
    if (text.isEmpty()){
        return 0;
    }
    const QFontMetrics metrics(font);
    return metrics.boundingRect(QRect(0, 0, std::max(1, width), 100000), Qt::TextWordWrap, text).height();
}

//  The same, wrapped between words only (a long word alone still breaks):
//  for sentences, which read badly cut inside a word.
const int WORDS = Qt::TextWordWrap;
int words_height(const QFont& font, int width, const QString& text){
    if (text.isEmpty()){
        return 0;
    }
    const QFontMetrics metrics(font);
    return metrics.boundingRect(QRect(0, 0, std::max(1, width), 100000), WORDS, text).height();
}

//  The colors of a card: dark, solid, white text (on the game and on the
//  chat alike).
const QColor CARD_BACK(22, 18, 34);
const QColor CARD_TEXT(255, 255, 255);
const QColor CARD_SOFT(214, 208, 232);
const QColor CARD_NOTE(255, 196, 92);

//  The sizes of a card at "scale" (1 = a picture 720 high).
struct CardMetrics{
    double k;
    int pad_x, pad_y, border, radius, gap;
    explicit CardMetrics(double scale)
        : k(std::max(0.25, scale))
        , pad_x(px(14)), pad_y(px(12)), border(px(5)), radius(px(10)), gap(px(6))
    {}
    int px(double value) const{
        return std::max(1, (int)std::lround(value * k));
    }
};

//  A card as wide as "size", at its top; transparent under it.
QImage card_image(const QSize& size){
    QImage image(size.expandedTo(QSize(1, 1)), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    return image;
}
void paint_card(QPainter& painter, const QRect& card, const QColor& accent, const CardMetrics& m){
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    QPainterPath shape;
    shape.addRoundedRect(QRectF(card), m.radius, m.radius);
    painter.setClipPath(shape);
    painter.fillRect(card, CARD_BACK);
    painter.fillRect(QRect(card.left(), card.top(), m.border, card.height()), accent);
}
//  The pill with the phase ("AUTO PLAY") at x, y: its width.
int paint_pill(QPainter& painter, int x, int y, int h, const QFont& font, const QString& text, const QColor& back, const QColor& fore, const CardMetrics& m){
    const int w = QFontMetrics(font).horizontalAdvance(text) + m.px(16);
    const QRect pill(x, y, w, h);
    painter.setPen(Qt::NoPen);
    painter.setBrush(back);
    painter.drawRoundedRect(pill, h / 2.0, h / 2.0);
    painter.setPen(fore);
    painter.setFont(font);
    painter.drawText(pill, Qt::AlignCenter, text);
    return w;
}

}

QImage draw_progress(const StoryProgress& p, const QSize& size, double scale){
    return draw_progress(p, size, scale, false, nullptr);
}
QImage draw_progress(const StoryProgress& p, const QSize& size, double scale, bool under_card, int* card_height){
    if (card_height != nullptr){
        *card_height = 0;
    }
    QImage image = card_image(size);
    if (!p.running || size.width() < 8 || size.height() < 8){
        return image;
    }
    const CardMetrics m(scale);
    const QColor accent(0x91, 0x46, 0xff);

    //  The texts (in English: the stream's language), short: the strip is narrow.
    //  Under the chat's card the pill and the game are left out: that card
    //  has them already.
    const QString title = under_card ? QString() : text_of(p.game);
    QString where;
    if (p.chapter > 0){
        where = QString("Chapter %1").arg(p.chapter);
    }
    if (p.part_count > 0){
        where += QString(where.isEmpty() ? "" : " · ") + QString("Part %1 of %2").arg(p.part_number).arg(p.part_count);
    }
    const QString part = text_of(p.part);
    const QString doing = p.doing.empty() ? QString()
        : p.step_count > 0 ? QString("Step %1 of %2: %3").arg(p.step).arg(p.step_count).arg(text_of(p.doing))
        : text_of(p.doing);
    const QString note = text_of(p.note);
    //  How much a failure would take back, and how long the run is
    //  (MajorLOL, 13 December 2026: the last save was not on the stream).
    const int64_t now = QDateTime::currentMSecsSinceEpoch();
    QStringList timing_parts;
    if (p.part_number > 0){
        timing_parts << (p.saved_when > 0 ? "Saved " + ago_text(now - p.saved_when) : QString("Not saved yet in this run"));
    }
    if (p.started_when > 0 && now > p.started_when){
        timing_parts << "run " + text_of(short_duration(now - p.started_when));
    }
    const QString timing = timing_parts.join(" \u00b7 ");

    const QFont phase_font = font_of(12 * m.k, QFont::Bold);
    const QFont title_font = font_of(18 * m.k, QFont::DemiBold);
    const QFont part_font = font_of(16 * m.k, QFont::DemiBold);
    const QFont small_font = font_of(15 * m.k, QFont::Normal);
    const QFont badge_label_font = font_of(15 * m.k, QFont::DemiBold);

    const int width = size.width();
    const int inner = std::max(1, width - 2 * m.pad_x - m.border);
    const int pill_h = under_card ? 0 : QFontMetrics(phase_font).height() + m.px(6);
    const int bar_h = p.part_count > 0 ? m.px(6) : 0;

    //  The badges: a line "Badges 8/8 · next: Earth", and under it a medal
    //  for each, spread over the card. Had: gold with its first letter; the
    //  next one: a light purple ring; the rest: a faint ring.
    const size_t badge_count = p.badges.size();
    size_t had = 0;
    size_t next = badge_count;
    for (size_t c = 0; c < badge_count; c++){
        const bool got = c < p.badges_had.size() && p.badges_had[c];
        had += got ? 1 : 0;
        if (!got && next == badge_count){
            next = c;
        }
    }
    //  (Two rows for the 18 of Scarlet and Violet: in one, no letter fits.)
    const int medal_gap = m.px(5);
    const size_t badge_rows = badge_count > 10 ? 2 : 1;
    const size_t in_row = (badge_count + badge_rows - 1) / badge_rows;
    const int medal = badge_count == 0 ? 0
        : std::max(4, std::min(m.px(24), (inner - (int)(in_row - 1) * medal_gap) / (int)in_row));
    QString badge_label;
    if (badge_count > 0){
        badge_label = QString("Badges %1/%2").arg(had).arg(badge_count);
        if (next < badge_count){
            badge_label += QString(" · next: %1").arg(text_of(p.badges[next]));
        }
    }
    const int badge_label_h = badge_label.isEmpty() ? 0 : QFontMetrics(badge_label_font).height();
    const int badges_h = badge_count == 0 ? 0
        : badge_label_h + m.px(4) + (int)badge_rows * (medal + medal_gap) - medal_gap;

    const int title_h = wrapped_height(title_font, inner, title);
    const int where_h = wrapped_height(small_font, inner, where);
    const int part_h = wrapped_height(part_font, inner, part);
    const int doing_h = wrapped_height(small_font, inner, doing);
    const int timing_h = wrapped_height(small_font, inner, timing);
    const int note_h = wrapped_height(small_font, inner, note);
    int height = m.pad_y + pill_h - (under_card ? m.gap : 0);
    //  The badges come right after the bar: a card cut short at the bottom
    //  of its box still shows them.
    for (int h : {title_h, where_h, part_h, bar_h, badges_h, timing_h, doing_h, note_h}){
        if (h > 0){
            height += m.gap + h;
        }
    }
    height = std::min(height + m.pad_y, size.height());
    const QRect card(0, 0, width, height);
    if (card_height != nullptr){
        *card_height = height;
    }

    QPainter painter(&image);
    paint_card(painter, card, accent, m);
    const int x = m.border + m.pad_x;
    int y = m.pad_y - (under_card ? m.gap : 0);
    if (!under_card){
        paint_pill(painter, x, y, pill_h, phase_font, "AUTO PLAY", accent, Qt::white, m);
        y += pill_h;
    }
    const auto text = [&](const QFont& font, const QColor& color, const QString& line, int h){
        if (h <= 0){
            return;
        }
        y += m.gap;
        painter.setFont(font);
        painter.setPen(color);
        painter.drawText(QRect(x, y, inner, h), Qt::AlignLeft | Qt::TextWordWrap, line);
        y += h;
    };
    text(title_font, CARD_TEXT, title, title_h);
    text(small_font, CARD_SOFT, where, where_h);
    text(part_font, CARD_TEXT, part, part_h);
    if (bar_h > 0){
        //  How far the story is.
        y += m.gap;
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(255, 255, 255, 40));
        painter.drawRoundedRect(QRect(x, y, inner, bar_h), bar_h / 2.0, bar_h / 2.0);
        const int done = (int)((int64_t)inner * (int64_t)std::min(p.part_number, p.part_count) / (int64_t)p.part_count);
        if (done > 0){
            painter.setBrush(accent.lighter(130));
            painter.drawRoundedRect(QRect(x, y, std::max(bar_h, done), bar_h), bar_h / 2.0, bar_h / 2.0);
        }
        y += bar_h;
    }
    if (badges_h > 0){
        y += m.gap;
        const QColor gold(0xff, 0xc8, 0x3d);
        const QColor next_ring = accent.lighter(160);
        painter.setFont(badge_label_font);
        painter.setPen(had == badge_count ? gold : CARD_TEXT);
        painter.drawText(QRect(x, y, inner, badge_label_h), Qt::AlignLeft | Qt::AlignVCenter, badge_label);
        y += badge_label_h + m.px(4);
        //  The medals spread over the whole width.
        const int spread = in_row > 1
            ? std::max(medal_gap, (inner - (int)in_row * medal) / (int)(in_row - 1))
            : 0;
        QFont letter_font = font_of(medal * 0.62, QFont::Bold);
        for (size_t c = 0; c < badge_count; c++){
            const int dx = x + (int)(c % in_row) * (medal + spread);
            if (dx + medal > x + inner + 1){
                continue;
            }
            const QRect circle(dx, y + (int)(c / in_row) * (medal + medal_gap), medal, medal);
            const bool got = c < p.badges_had.size() && p.badges_had[c];
            if (got){
                painter.setPen(QPen(QColor(0xb3, 0x80, 0x00), std::max(1, m.px(1.5))));
                painter.setBrush(gold);
            }else if (c == next){
                painter.setPen(QPen(next_ring, std::max(2, m.px(2.5))));
                painter.setBrush(Qt::NoBrush);
            }else{
                painter.setPen(QPen(QColor(255, 255, 255, 90), std::max(1, m.px(1.5))));
                painter.setBrush(Qt::NoBrush);
            }
            painter.drawEllipse(circle.adjusted(1, 1, -1, -1));
            if (medal >= 12 && !p.badges[c].empty()){
                painter.setFont(letter_font);
                painter.setPen(got ? QColor(0x3a, 0x26, 0x00) : c == next ? CARD_TEXT : QColor(255, 255, 255, 110));
                painter.drawText(circle, Qt::AlignCenter, QString(QChar(p.badges[c][0])).toUpper());
            }
        }
        y += (int)badge_rows * (medal + medal_gap) - medal_gap;
    }
    text(small_font, CARD_SOFT, timing, timing_h);
    text(small_font, CARD_SOFT, doing, doing_h);
    text(small_font, CARD_NOTE, note, note_h);
    return image;
}

QImage draw_scene_card(const Twitch::StreamStatus* status, const StoryProgress& story, const QSize& size, double scale){
    if (status == nullptr){
        return draw_progress(story, size, scale);
    }
    int top = 0;
    QImage image = draw_overlay(*status, size, scale, &top);
    //  Where the story is, under the chat's card, when there is room for
    //  more than a line (MajorLOL, 13 December 2026: the badges were not seen
    //  while the chat was read).
    const CardMetrics m(scale);
    const int below = top + m.gap;
    if (!story.running || size.height() - below < m.px(60)){
        return image;
    }
    const QImage under = draw_progress(story, QSize(size.width(), size.height() - below), scale, true, nullptr);
    QPainter painter(&image);
    painter.drawImage(0, below, under);
    return image;
}

QImage draw_pause_card(
    const ProgramRun& run, const StoryProgress& last_story,
    int64_t stream_started, int64_t now, bool chat,
    const QSize& size, double scale
){
    QImage image = card_image(size);
    if (size.width() < 8 || size.height() < 8){
        return image;
    }
    const CardMetrics m(scale);

    //  Which card: a program that is not a story (a shiny hunt), one that
    //  ended in this stream, or none yet.
    const bool running = run.running;
    const bool ended = !running && run.ended_when > 0 && run.ended_when >= stream_started;
    const bool failed = ended && run.end == ProgramRunEnd::FAILED;
    QString phase;
    QString title;
    QString since;
    QString reason;
    QColor accent;
    QColor on_accent = Qt::white;
    if (running){
        phase = "AUTO PLAY";
        title = text_of(run.title);
        since = run.started_when > 0 && now > run.started_when
            ? "Running for " + text_of(short_duration(now - run.started_when)) : QString();
        accent = QColor(0x91, 0x46, 0xff);
    }else if (ended){
        phase = run.end == ProgramRunEnd::FINISHED ? "RUN DONE" : "PAUSED";
        title = run.end == ProgramRunEnd::FINISHED ? QString("The run is done")
            : failed ? QString("The auto play hit a problem")
            : QString("The streamer paused the auto play");
        since = now > run.ended_when ? "Since " + ago_text(now - run.ended_when) : QString();
        if (failed || run.end == ProgramRunEnd::FINISHED){
            reason = text_of(reason_for_viewers(run.reason));
        }
        accent = failed ? QColor(0xff, 0x8a, 0x3d) : QColor(0x8a, 0x84, 0x9e);
        on_accent = failed ? QColor(0x2a, 0x12, 0x00) : QColor(Qt::white);
    }else{
        phase = "STARTING SOON";
        title = "The auto play starts in a moment";
        accent = QColor(0x5a, 0xa9, 0xff);
        on_accent = QColor(0x00, 0x1a, 0x33);
    }
    const QString hint = running ? QString()
        : QString(failed ? "It gets looked at, back soon." : "Back soon.") + (chat ? keep_commands(" Questions? !help") : QString());

    const QFont phase_font = font_of(12 * m.k, QFont::Bold);
    const QFont title_font = font_of(18 * m.k, QFont::DemiBold);
    const QFont small_font = font_of(15 * m.k, QFont::Normal);
    const int width = size.width();
    const int inner = std::max(1, width - 2 * m.pad_x - m.border);
    const int pill_h = QFontMetrics(phase_font).height() + m.px(6);
    const int title_h = words_height(title_font, inner, title);
    const int since_h = words_height(small_font, inner, since);
    const int reason_h = words_height(small_font, inner, reason);
    const int hint_h = words_height(small_font, inner, hint);
    int height = m.pad_y + pill_h;
    for (int h : {title_h, since_h, reason_h, hint_h}){
        if (h > 0){
            height += m.gap + h;
        }
    }
    height = std::min(height + m.pad_y, size.height());

    {
        QPainter painter(&image);
        paint_card(painter, QRect(0, 0, width, height), accent, m);
        const int x = m.border + m.pad_x;
        int y = m.pad_y;
        paint_pill(painter, x, y, pill_h, phase_font, phase, accent, on_accent, m);
        y += pill_h;
        const auto text = [&](const QFont& font, const QColor& color, const QString& line, int h){
            if (h <= 0){
                return;
            }
            y += m.gap;
            painter.setFont(font);
            painter.setPen(color);
            painter.drawText(QRect(x, y, inner, h), Qt::AlignLeft | WORDS, line);
            y += h;
        };
        text(title_font, CARD_TEXT, title, title_h);
        text(small_font, CARD_SOFT, since, since_h);
        text(small_font, CARD_NOTE, reason, reason_h);
        text(small_font, CARD_SOFT, hint, hint_h);
    }

    //  Where the story stopped, with its badges and last save, under it:
    //  the story of the program that ended (not of one before it).
    const bool story_of_run = ended && last_story.part_number > 0 && !last_story.game.empty() &&
        last_story.started_when >= run.started_when - 5000;
    const int below = height + m.gap;
    if (!story_of_run || size.height() - below < m.px(60)){
        return image;
    }
    StoryProgress shown = last_story;
    shown.running = true;
    shown.started_when = 0;     //  no run time that keeps counting
    shown.doing.clear();        //  the step and the note are over
    shown.note.clear();
    const QImage under = draw_progress(shown, QSize(width, size.height() - below), scale, true, nullptr);
    QPainter painter(&image);
    painter.drawImage(0, below, under);
    return image;
}

QImage draw_no_picture(const QSize& size, double scale, bool phone){
    QImage image = card_image(size);
    if (size.width() < 8 || size.height() < 8){
        return image;
    }
    const CardMetrics m(scale);
    const QColor accent(0xff, 0x8a, 0x3d);
    const QString phase = "NO PICTURE";
    const QString title = phone ? "The phone's picture is gone for a moment" : "The console's picture is gone for a moment";
    const QString hint = "It comes back by itself.";
    const QFont phase_font = font_of(12 * m.k, QFont::Bold);
    const QFont title_font = font_of(18 * m.k, QFont::DemiBold);
    const QFont small_font = font_of(15 * m.k, QFont::Normal);
    //  In the middle of the game, at most 420 (at 720p) wide.
    const int width = std::min(size.width(), m.px(420));
    const int inner = std::max(1, width - 2 * m.pad_x - m.border);
    const int pill_h = QFontMetrics(phase_font).height() + m.px(6);
    const int title_h = words_height(title_font, inner, title);
    const int hint_h = words_height(small_font, inner, hint);
    const int height = std::min(size.height(), m.pad_y + pill_h + m.gap + title_h + m.gap + hint_h + m.pad_y);
    const QRect card((size.width() - width) / 2, (size.height() - height) / 2, width, height);

    QPainter painter(&image);
    paint_card(painter, card, accent, m);
    const int x = card.left() + m.border + m.pad_x;
    int y = card.top() + m.pad_y;
    paint_pill(painter, x, y, pill_h, phase_font, phase, accent, QColor(0x2a, 0x12, 0x00), m);
    y += pill_h + m.gap;
    painter.setPen(CARD_TEXT);
    painter.setFont(title_font);
    painter.drawText(QRect(x, y, inner, title_h), Qt::AlignLeft | WORDS, title);
    y += title_h + m.gap;
    painter.setPen(CARD_SOFT);
    painter.setFont(small_font);
    painter.drawText(QRect(x, y, inner, hint_h), Qt::AlignLeft | WORDS, hint);
    return image;
}


//  ---- co-op

namespace{
const char* const COOP_FILE = "AIPlaysAll-Coop-Players.json";
const int64_t COOP_OLD_MS = 5000;

QString coop_path(){
    return QDir::tempPath() + "/" + COOP_FILE;
}
const char* how_word(CoopPlayer::How how){
    switch (how){
    case CoopPlayer::How::FRIEND: return "friend";
    case CoopPlayer::How::VIEWER: return "viewer";
    case CoopPlayer::How::GAMEPAD: return "gamepad";
    }
    return "friend";
}
}

std::string coop_status_json(const CoopStatus& status, int64_t now_ms){
    QJsonArray players;
    for (const CoopPlayer& player : status.players){
        QJsonObject item;
        item.insert("player", player.player);
        item.insert("how", how_word(player.how));
        item.insert("name", QString::fromStdString(player.name));
        item.insert("connected", player.connected);
        item.insert("delay_ms", player.delay_ms);
        item.insert("left_ms", (double)player.left_ms);
        players.append(item);
    }
    QJsonObject object;
    object.insert("time", (double)now_ms);
    object.insert("players", players);
    object.insert("chat", status.chat);
    object.insert("waiting", status.waiting);
    return QJsonDocument(object).toJson(QJsonDocument::Compact).toStdString();
}

bool coop_status_of_json(const std::string& json, int64_t now_ms, CoopStatus& out){
    out = CoopStatus();
    const QJsonObject object = QJsonDocument::fromJson(QByteArray::fromStdString(json)).object();
    const int64_t time = (int64_t)object.value("time").toDouble(0);
    if (time <= 0 || now_ms - time > COOP_OLD_MS || time - now_ms > COOP_OLD_MS){
        return false;
    }
    for (const QJsonValue& value : object.value("players").toArray()){
        const QJsonObject item = value.toObject();
        CoopPlayer player;
        player.player = std::clamp(item.value("player").toInt(2), 2, 4);
        const QString how = item.value("how").toString();
        player.how = how == "viewer" ? CoopPlayer::How::VIEWER
            : how == "gamepad" ? CoopPlayer::How::GAMEPAD
            : CoopPlayer::How::FRIEND;
        //  (A name of Twitch is at most 25 letters.)
        player.name = item.value("name").toString().left(25).toStdString();
        player.connected = item.value("connected").toBool();
        player.delay_ms = item.value("delay_ms").toInt(-1);
        player.left_ms = (int64_t)item.value("left_ms").toDouble(-1);
        if (out.players.size() < 3){
            out.players.push_back(player);
        }
    }
    out.chat = object.value("chat").toBool();
    out.waiting = std::max(0, object.value("waiting").toInt());
    return true;
}

void write_coop_status(const CoopStatus& status){
    if (status.empty()){
        if (QFile::exists(coop_path())){
            QFile::remove(coop_path());
        }
        return;
    }
    QSaveFile file(coop_path());
    if (!file.open(QIODevice::WriteOnly)){
        return;
    }
    const std::string json = coop_status_json(status, QDateTime::currentMSecsSinceEpoch());
    file.write(json.data(), (qint64)json.size());
    (void)file.commit();
}

bool read_coop_status(CoopStatus& out){
    QFile file(coop_path());
    if (!file.open(QIODevice::ReadOnly)){
        out = CoopStatus();
        return false;
    }
    return coop_status_of_json(file.read(16 * 1024).toStdString(), QDateTime::currentMSecsSinceEpoch(), out);
}

QImage draw_coop(const CoopStatus& status, const QSize& size, double scale, QPoint* at){
    if (at != nullptr){
        *at = QPoint(0, 0);
    }
    if (status.empty() || size.width() < 8 || size.height() < 8){
        return QImage();
    }
    const CardMetrics m(scale);
    const QColor accent(0x3d, 0x9b, 0xff);
    const QFont phase_font = font_of(11 * m.k, QFont::Bold);
    const QFont name_font = font_of(14 * m.k, QFont::DemiBold);
    const QFont small_font = font_of(13 * m.k, QFont::Normal);

    struct Row{
        QString left;
        QString right;
        bool soft;
    };
    std::vector<Row> rows;
    for (const CoopPlayer& player : status.players){
        QString who;
        switch (player.how){
        case CoopPlayer::How::VIEWER:
            who = text_of(player.name);
            break;
        case CoopPlayer::How::FRIEND:
            who = "Friend";
            break;
        case CoopPlayer::How::GAMEPAD:
            who = "Gamepad";
            break;
        }
        QString right;
        if (!player.connected){
            right = player.how == CoopPlayer::How::VIEWER ? "joining..." : "waiting";
        }else{
            if (player.delay_ms >= 0){
                right = QString("%1 ms").arg(player.delay_ms);
            }
            if (player.left_ms >= 0){
                right += (right.isEmpty() ? QString() : QString(QString(" ") + QChar(0xB7) + " ")) + clock_text(player.left_ms);
            }
        }
        rows.push_back(Row{QString("P%1  ").arg(player.player) + who, right, !player.connected});
    }
    QString hint;
    if (status.chat){
        hint = keep_commands(status.waiting > 0
            ? QString(QString("Type !join to play ") + QChar(0xB7) + QString(" %1 in line").arg(status.waiting))
            : QString("Type !join to play"));
    }

    const int width = std::min(size.width(), m.px(260));
    const int inner = std::max(1, width - 2 * m.pad_x - m.border);
    const int pill_h = QFontMetrics(phase_font).height() + m.px(6);
    const int row_h = QFontMetrics(name_font).height();
    const int hint_h = words_height(small_font, inner, hint);
    int height = m.pad_y + pill_h + m.pad_y;
    height += (int)rows.size() * (row_h + m.gap);
    if (!hint.isEmpty()){
        height += m.gap + hint_h;
    }
    height = std::min(size.height(), height);
    //  Only the card (it is laid on each picture of the stream: the less to
    //  lay, the better), top left, a little in from the edges: the bottom of
    //  most games has their text box, the top right the cards of the chat.
    if (at != nullptr){
        *at = QPoint(std::min(m.px(12), size.width() - width), std::min(m.px(12), std::max(0, size.height() - height)));
    }
    QImage image = card_image(QSize(width, height));
    const QRect card(0, 0, width, height);

    QPainter painter(&image);
    paint_card(painter, card, accent, m);
    const int x = card.left() + m.border + m.pad_x;
    int y = card.top() + m.pad_y;
    paint_pill(painter, x, y, pill_h, phase_font, "CO-OP", accent, QColor(0x00, 0x16, 0x33), m);
    y += pill_h + m.gap;
    const QFontMetrics name_metrics(name_font);
    for (const Row& row : rows){
        painter.setFont(name_font);
        const int right_w = row.right.isEmpty() ? 0 : name_metrics.horizontalAdvance(row.right) + m.px(8);
        painter.setPen(row.soft ? CARD_SOFT : CARD_TEXT);
        painter.drawText(
            QRect(x, y, std::max(1, inner - right_w), row_h), Qt::AlignLeft | Qt::AlignVCenter,
            name_metrics.elidedText(row.left, Qt::ElideRight, std::max(1, inner - right_w))
        );
        if (!row.right.isEmpty()){
            painter.setPen(row.soft ? CARD_SOFT : CARD_NOTE);
            painter.drawText(QRect(x, y, inner, row_h), Qt::AlignRight | Qt::AlignVCenter, row.right);
        }
        y += row_h + m.gap;
    }
    if (!hint.isEmpty()){
        y += m.gap;
        painter.setPen(CARD_SOFT);
        painter.setFont(small_font);
        painter.drawText(QRect(x, y, inner, hint_h), Qt::AlignLeft | WORDS, hint);
    }
    return image;
}

QImage draw_commentary(const QString& text, bool from_claude, int most_width, double scale){
    const CardMetrics m(scale);
    if (text.isEmpty() || most_width < 8){
        return QImage();
    }
    const QColor accent(0x7a, 0xb8, 0xff);
    //  (Not "Claude": it can be another model, see Assistant_Claude.h.)
    const QString phase = from_claude ? "COMMENTARY \u00B7 AI" : "COMMENTARY";
    const QFont phase_font = font_of(12 * m.k, QFont::Bold);
    const QFont line_font = font_of(17 * m.k, QFont::DemiBold);
    const QFontMetrics line_metrics(line_font);
    //  As wide as the line needs, at most 640 (at 720p) and "most_width".
    const int most = std::min(most_width, m.px(640));
    const int wanted = line_metrics.horizontalAdvance(text) + 2 * m.pad_x + m.border + m.px(4);
    const int pill_w = QFontMetrics(phase_font).horizontalAdvance(phase) + m.px(16) + 2 * m.pad_x + m.border;
    const int width = std::max(std::min(most, wanted), std::min(most, pill_w));
    const int inner = std::max(1, width - 2 * m.pad_x - m.border);
    const int pill_h = QFontMetrics(phase_font).height() + m.px(6);
    const int line_h = words_height(line_font, inner, text);
    const int height = m.pad_y + pill_h + m.gap + line_h + m.pad_y;
    QImage image = card_image(QSize(width, height));
    const QRect card(0, 0, width, height);
    QPainter painter(&image);
    paint_card(painter, card, accent, m);
    const int x = card.left() + m.border + m.pad_x;
    int y = card.top() + m.pad_y;
    paint_pill(painter, x, y, pill_h, phase_font, phase, accent, QColor(0x06, 0x1a, 0x33), m);
    y += pill_h + m.gap;
    painter.setPen(CARD_TEXT);
    painter.setFont(line_font);
    painter.drawText(QRect(x, y, inner, line_h), Qt::AlignLeft | WORDS, text);
    return image;
}

QImage draw_overlay(const Twitch::StreamStatus& s, const QSize& size, double scale, int* card_height){
    if (card_height != nullptr){
        *card_height = 0;
    }
    QImage image = card_image(size);
    if (size.width() < 8 || size.height() < 8){
        return image;
    }
    using Twitch::Phase;
    const CardMetrics m(scale);
    const auto px = [&m](double value){
        return m.px(value);
    };

    const bool voting = s.phase == Phase::VOTING;
    const bool detour = s.phase == Phase::DEVIATION;
    //  Won, not started yet (MajorLOL, 13 December 2026: "CHAT DETOUR 10:00"
    //  stood still while the auto play went on): no clock, but when.
    const bool queued = detour && s.queued;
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

    //  The texts, short (in English: the stream's language).
    const bool rescue = s.rescue && (voting || detour);
    const QString place = text_of(Twitch::place_for_viewers(s.rescue_what));
    const QString phase = rescue ? "RESCUE MISSION"
        : voting ? "CHAT VOTES"
        : queued ? "DETOUR NEXT"
        : detour ? "CHAT DETOUR"
        : returning && s.reloading ? "BACK TO THE SAVE"
        : returning ? "BACK TO THE PATH"
        : "AUTO PLAY";
    const QString timer = voting || (detour && !queued) ? clock_text(s.remaining_ms) : QString();
    const QString title = rescue && voting && !place.isEmpty() ? "Stuck at " + place
        : text_of(detour || returning ? s.deviation : s.game);
    const QString by = (detour || returning) && !s.deviation_by.empty() ? "by " + text_of(s.deviation_by) : QString();
    const QString thought = detour && !s.thought.empty() ? QString("“%1”").arg(text_of(s.thought)) : QString();
    const QString bets = detour && s.bets
        ? keep_commands(QString("Will the AI make it? !bet yes 10 or !bet no 10  (yes %1 · no %2)").arg(s.bets_yes).arg(s.bets_no))
        : QString();
    const QString note = returning || cooldown ? text_of(s.note) : QString();
    //  The detour that ended last: whose idea, and how it went.
    QString last;
    if ((auto_play || cooldown) && !s.last_idea.empty()){
        last = QString("Last detour: \u201c%1\u201d").arg(text_of(s.last_idea));
        if (!s.last_by.empty()){
            last += " by " + text_of(s.last_by);
        }
        if (!s.last_outcome.empty()){
            last += " \u00b7 " + text_of(s.last_outcome);
        }
    }
    QString hint;
    if (auto_play){
        hint = keep_commands("Spotted something? !detour <idea>");
    }else if (cooldown){
        hint = "Next detour in " + clock_text(s.cooldown_ms);
    }else if (queued){
        hint = text_of(s.queued_when) + ".";
    }else if (voting){
        hint = s.rescue
            ? keep_commands(s.choices.empty() ? QString("Give the AI a tip: !tip <idea>") : QString("Tip: !tip <idea>   Vote: !1 !2 !3"))
            : keep_commands("Vote with !1 !2 !3");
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
        ? keep_commands(QString("!go %1   !ignore %2").arg(s.alarm_go).arg(s.alarm_ignore))
        : QString();

    const QFont phase_font = font_of(12 * m.k, QFont::Bold);
    const QFont timer_font = font_of(26 * m.k, QFont::ExtraBold);
    const QFont title_font = font_of(18 * m.k, QFont::DemiBold);
    const QFont small_font = font_of(15 * m.k, QFont::Normal);
    const QFont thought_font = font_of(15 * m.k, QFont::Normal, true);
    const QFont line_font = font_of(15 * m.k, QFont::Normal);
    const QFont bets_font = font_of(14 * m.k, QFont::DemiBold);
    const QFont alarm_font = font_of(18 * m.k, QFont::ExtraBold);
    const QFont alarm_small = font_of(14 * m.k, QFont::DemiBold);

    const int width = size.width();
    const int inner = std::max(1, width - 2 * m.pad_x - m.border);

    //  The heights.
    const int pill_h = QFontMetrics(phase_font).height() + px(6);
    const int top_h = std::max(pill_h, QFontMetrics(timer_font).height());
    const int alarm_h = alarm.isEmpty() ? 0
        : px(8) + wrapped_height(alarm_font, inner, alarm) + QFontMetrics(alarm_small).height() + px(8);
    const int title_h = wrapped_height(title_font, inner, title);
    const int by_h = wrapped_height(small_font, inner, by);
    const int thought_h = thought.isEmpty() ? 0 : wrapped_height(thought_font, inner - px(16), thought) + px(10);
    const int bets_h = bets.isEmpty() ? 0 : wrapped_height(bets_font, inner - px(16), bets) + px(8);
    const int last_h = last.isEmpty() ? 0 : words_height(small_font, inner - px(16), last) + px(8);
    std::vector<int> choice_h;
    for (const QString& line : choices){
        choice_h.push_back(wrapped_height(line_font, inner - px(16), line) + px(8));
    }
    const int note_h = wrapped_height(small_font, inner, note);
    const int hint_h = wrapped_height(small_font, inner, hint);

    int height = m.pad_y + alarm_h + top_h;
    if (title_h > 0) height += m.gap + title_h;
    if (by_h > 0) height += px(2) + by_h;
    if (thought_h > 0) height += m.gap + thought_h;
    if (bets_h > 0) height += m.gap + bets_h;
    if (!choice_h.empty()){
        height += px(2);
        for (int h : choice_h){
            height += px(5) + h;
        }
    }
    if (note_h > 0) height += m.gap + note_h;
    if (last_h > 0) height += m.gap + last_h;
    if (hint_h > 0) height += m.gap + hint_h;
    height = std::min(height + m.pad_y, size.height());
    const QRect card(0, 0, width, height);
    if (card_height != nullptr){
        *card_height = height;
    }

    QPainter painter(&image);
    paint_card(painter, card, accent, m);

    const int x = m.border + m.pad_x;
    int y = 0;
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
        const int alarm_line = wrapped_height(alarm_font, inner, alarm);
        painter.drawText(QRect(x, y + px(8), inner, alarm_line), Qt::AlignLeft | Qt::TextWordWrap, alarm);
        painter.setFont(alarm_small);
        painter.drawText(QRect(x, y + px(8) + alarm_line, inner, QFontMetrics(alarm_small).height()), Qt::AlignLeft | Qt::AlignVCenter, alarm_votes);
        y += alarm_h;
    }
    y += m.pad_y;

    //  The phase and the timer.
    paint_pill(painter, x, y + (top_h - pill_h) / 2, pill_h, phase_font, phase, accent, on_accent, m);
    if (!timer.isEmpty()){
        painter.setPen(CARD_TEXT);
        painter.setFont(timer_font);
        painter.drawText(QRect(x, y, inner, top_h), Qt::AlignRight | Qt::AlignVCenter, timer);
    }
    y += top_h;

    const auto text_block = [&](const QFont& font, const QColor& color, const QString& text, int h, int gap){
        if (h <= 0){
            return;
        }
        y += gap;
        painter.setPen(color);
        painter.setFont(font);
        painter.drawText(QRect(x, y, inner, h), Qt::TextWordWrap, text);
        y += h;
    };
    const auto boxed = [&](const QFont& font, const QColor& back, const QString& text, int h, int pad_v){
        if (h <= 0){
            return;
        }
        y += m.gap;
        painter.setPen(Qt::NoPen);
        painter.setBrush(back);
        painter.drawRoundedRect(QRect(x, y, inner, h), px(6), px(6));
        painter.setPen(CARD_TEXT);
        painter.setFont(font);
        painter.drawText(QRect(x + px(8), y + pad_v, inner - px(16), h - 2 * pad_v), Qt::TextWordWrap, text);
        y += h;
    };
    text_block(title_font, CARD_TEXT, title, title_h, m.gap);
    text_block(small_font, CARD_SOFT, by, by_h, px(2));
    boxed(thought_font, QColor(255, 255, 255, 24), thought, thought_h, px(5));
    boxed(bets_font, QColor(255, 210, 63, 56), bets, bets_h, px(4));
    if (!choice_h.empty()){
        y += px(2);
        for (size_t c = 0; c < (size_t)choices.size(); c++){
            y += px(5);
            const QRect row(x, y, inner, choice_h[c]);
            QPainterPath row_shape;
            row_shape.addRoundedRect(QRectF(row), px(6), px(6));
            painter.save();
            painter.setClipPath(row_shape, Qt::IntersectClip);
            painter.fillRect(row, QColor(255, 255, 255, 24));
            const int bar = (int)((int64_t)inner * (int64_t)s.choices[c].votes / (int64_t)most);
            painter.fillRect(QRect(x, y, bar, choice_h[c]), QColor(245, 180, 0, 96));
            painter.restore();
            painter.setPen(CARD_TEXT);
            painter.setFont(line_font);
            painter.drawText(row.adjusted(px(8), px(4), -px(8), -px(4)), Qt::TextWordWrap, choices[c]);
            y += choice_h[c];
        }
    }
    text_block(small_font, CARD_NOTE, note, note_h, m.gap);
    if (last_h > 0){
        y += m.gap;
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0, 194, 122, 48));
        painter.drawRoundedRect(QRect(x, y, inner, last_h), px(6), px(6));
        painter.setPen(CARD_TEXT);
        painter.setFont(small_font);
        painter.drawText(QRect(x + px(8), y + px(4), inner - px(16), last_h - px(8)), WORDS, last);
        y += last_h;
    }
    text_block(small_font, CARD_SOFT, hint, hint_h, m.gap);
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

QImage draw_chat(const std::vector<ChatLine>& lines, const QString& channel, bool connected, const QSize& size, int top, double scale){
    QImage image(size.expandedTo(QSize(1, 1)), QImage::Format_ARGB32_Premultiplied);
    image.fill(QColor(0x18, 0x18, 0x1b));
    if (size.width() < 16 || size.height() < 16){
        return image;
    }
    const double k = scale > 0 ? scale : size.height() / 720.0;
    const int pad = std::max(4, (int)std::lround(10 * k));
    const QFont font = font_of(std::max(10.0, 15 * k), QFont::Normal);
    QFont bold = font;
    bold.setWeight(QFont::Bold);

    QPainter painter(&image);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    //  The head: "Chat" and the channel (as high as scene_parts() leaves it).
    const int head = chat_head_height(k);
    painter.fillRect(QRect(0, 0, size.width(), head), QColor(0x0e, 0x0e, 0x10));
    painter.fillRect(QRect(0, head - 1, size.width(), 1), QColor(0x2f, 0x2f, 0x35));
    painter.setFont(bold);
    painter.setPen(QColor(0xef, 0xef, 0xf1));
    const QString title = channel.isEmpty() ? QString("Chat") : "Chat · #" + channel;
    painter.drawText(QRect(pad, 0, size.width() - 2 * pad, head), Qt::AlignLeft | Qt::AlignVCenter,
        QFontMetrics(bold).elidedText(title, Qt::ElideRight, size.width() - 2 * pad));

    const int width = size.width() - 2 * pad;
    int bottom = size.height() - pad;
    //  The lines stay under the head and under the cards.
    const int first = std::clamp(std::max(head, top), head, size.height());
    if (bottom - first < QFontMetrics(font).height()){
        return image;
    }
    if (lines.empty()){
        painter.setFont(font);
        painter.setPen(QColor(0xad, 0xad, 0xb8));
        painter.setClipRect(QRect(0, first, size.width(), size.height() - first));
        painter.drawText(QRect(pad, first + pad, width, bottom - first - pad), Qt::AlignLeft | Qt::AlignBottom | Qt::TextWordWrap,
            connected ? keep_commands("Welcome to the chat! Type !help to see how to play along.") : QString("Connecting to the chat..."));
        return image;
    }

    painter.setClipRect(QRect(0, first, size.width(), size.height() - first));
    const int space = std::max(2, (int)std::lround(6 * k));
    const int line_height = std::max(1, QFontMetrics(font).lineSpacing());
    //  A message gets at most a few lines; a longer one ends in "...".
    const int most_lines = std::max(1, std::min(4, (bottom - first) / line_height));
    const QColor text_color(0xef, 0xef, 0xf1);
    for (size_t c = lines.size(); c-- > 0;){
        const ChatLine& line = lines[c];
        QString full = line.name + ": " + line.text;
        const int name_length = (int)line.name.size() + 1;
        auto lay_out = [&](QTextLayout& layout, const QString& text){
            QTextLayout::FormatRange name_range;
            name_range.start = 0;
            name_range.length = name_length;
            name_range.format.setFont(bold);
            name_range.format.setForeground(line.color);
            QTextLayout::FormatRange text_range;
            text_range.start = name_length;
            text_range.length = std::max(0, (int)text.size() - name_length);
            text_range.format.setForeground(text_color);
            layout.setText(text);
            layout.setFont(font);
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
            return (int)std::ceil(height);
        };
        QTextLayout layout;
        int h = lay_out(layout, full);
        if (layout.lineCount() > most_lines){
            //  Cut on the last line it may have, with "..." at its end.
            const int cut = std::max(name_length, layout.lineAt(most_lines - 1).textStart());
            //  The name is on that line too when the message has only one.
            const int name_width = cut == name_length ? QFontMetrics(bold).horizontalAdvance(full.left(cut)) : 0;
            const QString rest = QFontMetrics(font).elidedText(full.mid(cut), Qt::ElideRight, std::max(1, width - name_width - 2));
            full = full.left(cut) + rest;
            h = lay_out(layout, full);
            //  Still too long (the name itself is): whatever fits.
            h = std::min(h, most_lines * line_height);
        }
        //  Not whole above the cards: it and the older lines are left out.
        if (bottom - h < first){
            break;
        }
        bottom -= h;
        layout.draw(&painter, QPointF(pad, bottom));
        bottom -= space;
    }
    return image;
}

int drawn_bottom(const QImage& image){
    if (image.isNull()){
        return 0;
    }
    const QImage argb = image.format() == QImage::Format_ARGB32_Premultiplied || image.format() == QImage::Format_ARGB32
        ? image : image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    for (int y = argb.height(); y-- > 0;){
        const QRgb* row = reinterpret_cast<const QRgb*>(argb.constScanLine(y));
        for (int x = 0; x < argb.width(); x++){
            if (qAlpha(row[x]) != 0){
                return y + 1;
            }
        }
    }
    return 0;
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
    m_thread = PoolThread([this, name]{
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
    if (line.command == "USERNOTICE"){
        //  A sub, a gifted sub or a raid: the commentator thanks them.
        const std::string kind = tag("msg-id");
        if (kind == "sub" || kind == "resub" || kind == "subgift" || kind == "submysterygift"){
            Commentary::viewer_support(Commentary::Support::SUBSCRIPTION, tag("login"), tag("display-name"));
        }else if (kind == "raid"){
            Commentary::viewer_support(Commentary::Support::RAID, tag("msg-param-login"), tag("msg-param-displayName"));
        }
        return false;
    }
    Twitch::ChatMessage message;
    if (!Twitch::chat_message_of(line, message) || message.text.empty()){
        return false;
    }
    //  The commentator greets and answers (AIPlaysAll_Commentary.h), and
    //  thanks for bits.
    Commentary::viewer_message(message.login, message.name, message.text, tag("first-msg") == "1", message.broadcaster);
    if (!tag("bits").empty()){
        Commentary::viewer_support(Commentary::Support::BITS, message.login, message.name);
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
    int width, int height, [[maybe_unused]] bool fast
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
        int x = x0;
#ifdef PA_AutoDispatch_x64_13_Haswell
        if (fast && CPU_CAPABILITY_CURRENT.OK_13_Haswell){
            x += blend_rows_x64_AVX2(rows[0] + x0, rows[1] + x0, x1 - x0, outs[0] + x0, outs[1] + x0, uv + x0);
        }
#endif
        for (; x < x1; x += 2){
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
        check(plain.scale == 1.0 && scene_parts(1920, 1080, false, true).scale == 1.5, "the text grows with the picture");
        check(scene_parts(1280, 1024, true, true).scale == 1.0, "a picture high for its width: the text as wide as the column allows");
        check(keep_commands("Type !detour now") == QString("Type !") + QChar(0x2060) + "detour now", "!detour stays on one line");
        const SceneParts chat = scene_parts(1280, 720, true, false);
        check(!chat.chat.isEmpty() && chat.chat.right() == 1279, "the chat is a column on the right");
        check(!chat.game.intersects(chat.chat), "the game and the chat do not overlap");
        check(chat.game.height() == 720, "the game is as high as the picture");
        check(chat.overlay.isEmpty(), "no overlay when it is off");
        const SceneParts both = scene_parts(1280, 720, true, true);
        check(both.chat.contains(both.overlay) && both.overlay.top() >= chat_head_height(both.scale), "the card is in the column, under its head");
    }

    //  The black edges of the game.
    {
        //  A game of 960 x 640 in the middle of 1280 x 720.
        const QRect game(160, 40, 960, 640);
        const auto dark = [&](int x, int y){
            return !game.contains(x, y);
        };
        check(content_area(1280, 720, dark) == game, "the black edges are found");
        const QRect all(0, 0, 1280, 720);
        const QRect black = content_area(1280, 720, [](int, int){ return true; });
        const QRect text = content_area(1280, 720, [](int x, int y){ return !(x > 600 && x < 700 && y > 300 && y < 400); });
        check(black.isEmpty(), "all black: nothing is found");
        check(!text.isEmpty() && game.contains(text) && text.width() <= 100, "a bit of text on black is found as small as it is");
        check(content_area(1280, 720, [](int, int){ return false; }) == all, "no edges: all of it");

        //  "times" checks with the same picture; the cut after them.
        const auto look = [](ContentCrop& crop, const QRect& found, int times){
            QRect cut;
            for (int c = 0; c < times; c++){
                cut = crop.update(1280, 720, found);
            }
            return cut;
        };
        ContentCrop crop;
        check(look(crop, black, 5) == all && look(crop, text, 5) == all, "a dark screen at the start: all of it");
        check(look(crop, game, 2) == all, "a smaller cut not at once");
        check(look(crop, game, 1) == game, "a smaller cut after three times");
        //  A door or a battle: black, a circle that opens, the game again
        //  (29 December 2026: the game became small at each of them, and
        //  large again three seconds later).
        bool steady = look(crop, black, 1) == game;
        steady &= look(crop, QRect(500, 220, 280, 280), 1) == game;
        steady &= look(crop, QRect(340, 60, 600, 600), 1) == game;
        steady &= look(crop, game, 1) == game && look(crop, black, 200) == game && look(crop, text, 200) == game;
        check(steady, "a black screen, and one that opens from black, leave the cut as it is");
        const QRect cave(400, 120, 480, 480);
        check(look(crop, cave, 30) == game && look(crop, game, 1) == game, "a dark cave leaves the cut as it is");
        const QRect message(0, 0, 1120, 680);
        check(look(crop, message, 1) == message, "a message of the console next to the game is shown at once");
        check(look(crop, message, 4) == message && look(crop, game, 2) == message && look(crop, game, 1) == game,
            "and three checks after it the game is large again");
        check(look(crop, all, 1) == all && look(crop, all, 20) == all, "the menu of the console is shown at once");
        const QRect smaller(320, 120, 640, 480);
        check(look(crop, smaller, 3) == smaller, "another game after it gets its own cut");
        check(look(crop, QRect(330, 130, 600, 400), 59) == smaller && look(crop, QRect(330, 130, 600, 400), 1) == QRect(330, 130, 600, 400),
            "what stays smaller for a minute is taken after all");
        crop.reset();
        check(look(crop, QRect(0, 90, 1280, 540), 30) == all, "the bars of a film scene are not the edges of the game");
        crop.reset();
        look(crop, game, 1);
        look(crop, QRect(300, 200, 400, 300), 1);
        check(look(crop, game, 1) == all, "a cut that changes is not taken");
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
    //  The same with the fast code, to the last bit: layers of all sizes and
    //  places, solid, empty and in between.
    {
        uint32_t seed = 1;
        const auto next = [&seed](int below){
            seed = seed * 1664525 + 1013904223;
            return (int)((seed >> 8) % (uint32_t)below);
        };
        int differ = 0;
        for (int c = 0; c < 500; c++){
            QImage layer(1 + next(90), 1 + next(12), QImage::Format_ARGB32_Premultiplied);
            const int kind = next(4);
            for (int y = 0; y < layer.height(); y++){
                QRgb* line = reinterpret_cast<QRgb*>(layer.scanLine(y));
                for (int x = 0; x < layer.width(); x++){
                    const int a = kind == 0 ? 255 : kind == 1 ? next(256) : kind == 2 ? next(3) : (next(3) == 0 ? next(256) : 0);
                    line[x] = qRgba(next(a + 1), next(a + 1), next(a + 1), a);
                }
            }
            const int w = 64 + 2 * next(20);
            const int h = 16;
            std::vector<uint8_t> luma[2];
            std::vector<uint8_t> chroma[2];
            for (int k = 0; k < w * h; k++){
                luma[0].push_back((uint8_t)next(256));
            }
            for (int k = 0; k < w * h / 2; k++){
                chroma[0].push_back((uint8_t)next(256));
            }
            luma[1] = luma[0];
            chroma[1] = chroma[0];
            const int left = next(140) - 60;
            const int top = next(30) - 10;
            for (int k = 0; k < 2; k++){
                blend_nv12(layer, left, top, luma[k].data(), w, chroma[k].data(), w, w, h, k == 0);
            }
            differ += luma[0] == luma[1] && chroma[0] == chroma[1] ? 0 : 1;
        }
        check(differ == 0, "the fast code lays 500 layers as the slow code does");
    }

    //  The overlay: a card at the top of its box, nothing under it.
    {
        Twitch::StreamStatus status;
        status.phase = Twitch::Phase::VOTING;
        status.game = "Pokemon FireRed: Auto Story";
        status.remaining_ms = 42000;
        Twitch::Choice a;
        a.idea = "catch a Pikachu";
        a.by = "ash";
        a.votes = 3;
        status.choices.push_back(a);
        const QImage card = draw_overlay(status, QSize(300, 400), 1.0);
        check(card.size() == QSize(300, 400), "the overlay has its size");
        check(qAlpha(card.pixel(30, 20)) == 255, "the overlay draws its card, solid");
        check(qAlpha(card.pixel(150, 395)) == 0, "the overlay is transparent under its card");
        status.alarm = true;
        status.alarm_what = "a shiny Pidgey";
        check(!draw_overlay(status, QSize(300, 400), 1.0).isNull(), "the overlay draws the shiny alarm");
        check(!draw_overlay(status, QSize(4, 4), 1.0).isNull(), "a tiny overlay does not fail");
        status.alarm = false;
        status.rescue = true;
        status.rescue_what = "C11_02_ZAPDOS (Zapdos in the Power Plant (Ultra Balls))";
        check(qAlpha(draw_overlay(status, QSize(300, 400), 1.5).pixel(30, 20)) == 255, "the rescue card is drawn");
    }
    //  Without the chat: where the story is.
    {
        StoryProgress progress;
        check(qAlpha(draw_progress(progress, QSize(300, 400), 1.0).pixel(30, 20)) == 0, "no story: the progress card is empty");
        progress.running = true;
        progress.game = "Pokemon FireRed: Auto Story";
        progress.chapter = 8;
        progress.part = "Grind for Giovanni";
        progress.part_number = 80;
        progress.part_count = 120;
        progress.step = 2;
        progress.step_count = 5;
        progress.doing = "Grind: Pokemon Mansion";
        progress.badges = {"Boulder", "Cascade"};
        progress.badges_had = {true, false};
        const QImage card = draw_progress(progress, QSize(300, 400), 1.0);
        check(card.size() == QSize(300, 400) && qAlpha(card.pixel(30, 20)) == 255, "the progress card is drawn");
        check(qAlpha(card.pixel(150, 395)) == 0, "the progress card is transparent under it");
        check(!draw_progress(progress, QSize(4, 4), 1.0).isNull(), "a tiny progress card does not fail");
        int one_row = 0;
        draw_progress(progress, QSize(300, 400), 1.0, false, &one_row);
        StoryProgress many = progress;
        many.badges.assign(18, "Boulder");
        many.badges_had.assign(18, true);
        int two_rows = 0;
        draw_progress(many, QSize(300, 400), 1.0, false, &two_rows);
        check(two_rows > one_row, "18 badges take two rows");

        //  With the chat: the story (and its badges) under the chat's card.
        Twitch::StreamStatus status;
        status.phase = Twitch::Phase::AUTO_PLAY;
        status.game = "Pokemon FireRed: Auto Story";
        int top = 0;
        const QImage chat_card = draw_overlay(status, QSize(300, 400), 1.0, &top);
        check(top > 0 && top < 400 && qAlpha(chat_card.pixel(150, top + 20)) == 0, "the chat's card says how high it is");
        const QImage both = draw_scene_card(&status, progress, QSize(300, 400), 1.0);
        check(qAlpha(both.pixel(30, top + 30)) == 255, "the story is drawn under the chat's card");
        StoryProgress none;
        check(qAlpha(draw_scene_card(&status, none, QSize(300, 400), 1.0).pixel(30, top + 30)) == 0, "no story: only the chat's card");
        check(qAlpha(draw_scene_card(nullptr, progress, QSize(300, 400), 1.0).pixel(30, 20)) == 255, "no chat: the story alone");
        int height = 0;
        draw_progress(progress, QSize(300, 400), 1.0, true, &height);
        int alone = 0;
        draw_progress(progress, QSize(300, 400), 1.0, false, &alone);
        check(height > 0 && height < alone, "under the chat's card the story leaves out its head");
    }

    //  The last save and the run's time: a line more on the card.
    {
        StoryProgress progress;
        progress.running = true;
        progress.game = "g";
        progress.part = "Defeat Brock (Boulder Badge)";
        progress.part_number = 5;
        progress.part_count = 10;
        int without = 0;
        draw_progress(progress, QSize(300, 600), 1.0, false, &without);
        progress.saved_when = QDateTime::currentMSecsSinceEpoch() - 5 * 60000;
        progress.saved_at = "Route 2";
        progress.started_when = QDateTime::currentMSecsSinceEpoch() - 2 * 3600000;
        int with = 0;
        draw_progress(progress, QSize(300, 600), 1.0, false, &with);
        check(with >= without, "the saved line has room");
    }

    //  The last detour, a line on the chat's card while the auto play runs.
    {
        Twitch::StreamStatus status;
        status.phase = Twitch::Phase::AUTO_PLAY;
        status.game = "g";
        int plain = 0;
        draw_overlay(status, QSize(300, 600), 1.0, &plain);
        status.last_idea = "catch the shiny";
        status.last_by = "misty";
        status.last_outcome = "made it in 3:12";
        int with = 0;
        draw_overlay(status, QSize(300, 600), 1.0, &with);
        check(with > plain, "the last detour is on the card");
        status.phase = Twitch::Phase::VOTING;
        int voting = 0;
        draw_overlay(status, QSize(300, 600), 1.0, &voting);
        status.last_idea.clear();
        int voting_plain = 0;
        draw_overlay(status, QSize(300, 600), 1.0, &voting_plain);
        check(voting == voting_plain, "not while the chat votes");
    }

    //  While no story and no chat game runs: the pause card.
    {
        const int64_t now = 10 * 3600000;
        ProgramRun run;
        StoryProgress last;
        const QImage soon = draw_pause_card(run, last, now - 60000, now, true, QSize(300, 600), 1.0);
        check(qAlpha(soon.pixel(30, 20)) == 255, "starting soon: a card");
        run.title = "Pokemon FRLG: Auto Story";
        run.started_when = now - 3600000;
        run.ended_when = now - 120000;
        run.end = ProgramRunEnd::FAILED;
        run.reason = "Player does not move.";
        const QImage paused = draw_pause_card(run, last, now - 7200000, now, true, QSize(300, 600), 1.0);
        check(qAlpha(paused.pixel(30, 20)) == 255, "paused: a card");
        last.game = "Pokemon FireRed: Auto Story";
        last.part = "Defeat Brock (Boulder Badge)";
        last.part_number = 5;
        last.part_count = 10;
        last.started_when = run.started_when + 1000;
        last.badges = {"Boulder", "Cascade"};
        last.badges_had = {true, false};
        const QImage with_story = draw_pause_card(run, last, now - 7200000, now, true, QSize(300, 600), 1.0);
        int opaque_without = 0;
        int opaque_with = 0;
        for (int y = 0; y < 600; y++){
            opaque_without += qAlpha(paused.pixel(30, y)) == 255 ? 1 : 0;
            opaque_with += qAlpha(with_story.pixel(30, y)) == 255 ? 1 : 0;
        }
        check(opaque_with > opaque_without, "paused: the story of the run under it");
        last.started_when = run.started_when - 3600000;
        const QImage old_story = draw_pause_card(run, last, now - 7200000, now, true, QSize(300, 600), 1.0);
        check(old_story == paused, "paused: not the story of an older run");
        run.running = true;
        check(qAlpha(draw_pause_card(run, last, now - 7200000, now, false, QSize(300, 600), 1.0).pixel(30, 20)) == 255, "a program that is not a story: a card");
        check(!draw_pause_card(run, last, 0, now, false, QSize(4, 4), 1.0).isNull(), "a tiny pause card does not fail");
    }

    //  No picture: a card in the middle of the game.
    {
        const QImage card = draw_no_picture(QSize(960, 720), 1.0, false);
        check(qAlpha(card.pixel(480, 360)) == 255, "no picture: a card in the middle");
        check(qAlpha(card.pixel(5, 5)) == 0, "no picture: the rest stays as it is");
        check(!draw_no_picture(QSize(4, 4), 1.0, true).isNull(), "a tiny no-picture card does not fail");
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

        //  The cards lie over the column down to "top": no line above it,
        //  the oldest lines left out, a long one cut short.
        std::vector<ChatLine> many;
        for (int c = 0; c < 30; c++){
            ChatLine more = line;
            more.text = QString("line %1 of the chat that wraps over more than one line in the column").arg(c);
            many.push_back(more);
        }
        ChatLine longest = line;
        longest.text = QString("word ").repeated(200);
        many.push_back(longest);
        const int top = 400;
        const QImage under = draw_chat(many, "aiplaysall", true, QSize(320, 720), top);
        const QImage plain = draw_chat({}, "aiplaysall", true, QSize(320, 720), 720);
        bool clean = true;
        for (int y = chat_head_height(1.0); y < top && clean; y++){
            for (int x = 0; x < 320; x++){
                if (under.pixel(x, y) != plain.pixel(x, y)){
                    clean = false;
                    break;
                }
            }
        }
        check(clean, "no chat line above the cards");
        bool drawn = false;
        for (int y = top; y < 720 && !drawn; y++){
            for (int x = 0; x < 320; x++){
                if (under.pixel(x, y) != plain.pixel(x, y)){
                    drawn = true;
                    break;
                }
            }
        }
        check(drawn, "the newest lines are drawn under the cards");
        check(!draw_chat(many, "aiplaysall", true, QSize(320, 720), 715).isNull(), "a chat with no room left does not fail");
        QImage half(10, 20, QImage::Format_ARGB32_Premultiplied);
        half.fill(Qt::transparent);
        half.setPixel(3, 11, qRgba(255, 255, 255, 255));
        check(drawn_bottom(half) == 12, "drawn_bottom finds the lowest pixel");
    }

    //  The co-op card: who plays, and the file between the installations.
    {
        CoopStatus status;
        CoopPlayer viewer;
        viewer.player = 2;
        viewer.how = CoopPlayer::How::VIEWER;
        viewer.name = "Misty";
        viewer.connected = true;
        viewer.delay_ms = 48;
        viewer.left_ms = 192000;
        status.players.push_back(viewer);
        CoopPlayer pad;
        pad.player = 3;
        pad.how = CoopPlayer::How::GAMEPAD;
        pad.connected = true;
        status.players.push_back(pad);
        status.chat = true;
        status.waiting = 3;
        CoopStatus back;
        check(coop_status_of_json(coop_status_json(status, 1000000), 1001000, back), "the co-op status reads back");
        check(back.players.size() == 2 && back.players[0].name == "Misty" && back.players[0].how == CoopPlayer::How::VIEWER &&
            back.players[0].delay_ms == 48 && back.players[0].left_ms == 192000 && back.players[1].how == CoopPlayer::How::GAMEPAD &&
            back.chat && back.waiting == 3, "the co-op status keeps who plays");
        check(!coop_status_of_json(coop_status_json(status, 1000000), 1009000, back), "an old co-op status counts as nobody");
        check(!coop_status_of_json("not json", 1000000, back), "no JSON: nobody");
        QPoint at;
        const QImage card = draw_coop(status, QSize(960, 720), 1.0, &at);
        check(!card.isNull() && card.width() <= 260 && card.height() < 300 && at.x() < 40 && at.y() < 40,
            "the co-op card is small, in the top left of the game");
        check(draw_coop(CoopStatus(), QSize(960, 720), 1.0).isNull(), "no co-op: nothing is drawn");
    }

    return failed;
}



}
}
}
