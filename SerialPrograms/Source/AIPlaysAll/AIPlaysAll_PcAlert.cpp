/*  AIPlaysAll PC Alert
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <memory>
#include <mutex>
#include <QApplication>
#include <QDateTime>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QRegularExpression>
#include <QScreen>
#include <QTimer>
#include <QWidget>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Common/Qt/Redispatch.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "AIPlaysAll_Discord.h"
#include "AIPlaysAll_ErrorHelp.h"
#include "AIPlaysAll_Embed.h"
#include "AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Mobile.h"
#include "AIPlaysAll_PcAlert.h"
#include "AIPlaysAll_ShortSounds.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace PcAlert{


Alert alert_of(const std::string& title, const Fields& fields, const std::vector<std::string>& tags){
    static const QRegularExpression emoji(":[a-z0-9_]+:");
    constexpr qsizetype MOST_LINES = 3;
    constexpr qsizetype LONGEST_LINE = 110;

    Alert alert;
    alert.title = QString::fromStdString(title).remove(emoji).simplified();
    if (alert.title.contains("error", Qt::CaseInsensitive)){
        alert.kind = Kind::FAILED;
        if (alert.title.startsWith("Program Stopped", Qt::CaseInsensitive)){
            alert.title = tr_ui("The program stopped by an error");
        }
        //  A phone that waits for its owner is no error.
        for (const std::pair<std::string, std::string>& field : fields){
            if (phone_waits_for_person(QString::fromStdString(field.second))){
                alert.title = tr_ui("Look at your phone");
            }
        }
    }else if (alert.title.compare("Program Finished", Qt::CaseInsensitive) == 0){
        alert.kind = Kind::FINISHED;
        alert.title = tr_ui("The program is done");
    }else if (std::find(tags.begin(), tags.end(), "Showcase") != tags.end()){
        alert.kind = Kind::FOUND;
        if (alert.title == "Encounter Notification"){
            alert.title = tr_ui("Shiny found!");
        }
    }

    QStringList lines;
    //  An error that is known: what is wrong and what to do first, in the
    //  language of the interface, instead of its own words (AIPlaysAll_ErrorHelp.h).
    bool helped = false;
    if (alert.kind == Kind::FAILED){
        for (const std::pair<std::string, std::string>& field : fields){
            const ErrorHelp help = field.first == "Message:" ? error_help(QString::fromStdString(field.second)) : ErrorHelp();
            if (!help.known || helped){
                continue;
            }
            helped = true;
            if (help.title != alert.title){
                lines << help.title;
            }
            for (const QString& step : help.steps){
                if (lines.size() < MOST_LINES){
                    lines << (step.size() > LONGEST_LINE ? step.left(LONGEST_LINE - 3).trimmed() + "..." : step);
                }
            }
        }
    }
    for (const std::pair<std::string, std::string>& field : fields){
        if (field.first == HELP_FIELD || (helped && field.first == "Message:")){
            continue;
        }
        const QString name = QString::fromStdString(field.first).trimmed();
        if (name.startsWith("Current Session") || name.startsWith("Historical Stats")){
            continue;
        }
        const QStringList values = QString::fromStdString(field.second).remove(emoji).remove('`').remove("**")
            .split('\n', Qt::SkipEmptyParts);
        for (const QString& value : values){
            QString line = value.simplified();
            if (!line.isEmpty() && &value == &values.front() && name != "Message:"){
                line = name + " " + line;
            }
            if (line.size() > LONGEST_LINE){
                line = line.left(LONGEST_LINE - 3).trimmed() + "...";
            }
            if (!line.isEmpty() && lines.size() < MOST_LINES){
                lines << line;
            }
        }
    }
    alert.text = lines.join('\n');
    return alert;
}


bool Rules::take(Kind kind, int64_t now_ms){
    constexpr int64_t SAME_EVENT_MS = 60 * 1000;
    const auto recent = [&](Kind other){
        const auto iter = m_last.find(other);
        return iter != m_last.end() && now_ms >= iter->second && now_ms - iter->second < SAME_EVENT_MS;
    };
    const bool ended = kind == Kind::FINISHED || kind == Kind::FAILED;
    //  A hunt ends because of its shiny: that card stays.
    if ((ended && recent(kind)) || (kind == Kind::FINISHED && recent(Kind::FOUND))){
        return false;
    }
    m_last[kind] = now_ms;
    return true;
}


namespace{

struct Note{
    double hertz;
    int msec;
};
std::vector<Note> tune(Kind kind){
    switch (kind){
    case Kind::FOUND:
        return {{1046.5, 110}, {1318.5, 110}, {1568.0, 110}, {2093.0, 420}};
    case Kind::FINISHED:
        return {{784.0, 150}, {1046.5, 380}};
    case Kind::FAILED:
        return {{392.0, 220}, {293.7, 480}};
    case Kind::ATTENTION:
        return {{880.0, 160}, {880.0, 380}};
    }
    return {};
}

std::vector<float> sound_of(const std::vector<Note>& notes){
    constexpr int RATE = ShortSounds::RATE;
    constexpr double PI = 3.14159265358979;
    std::vector<float> sound;
    for (const Note& note : notes){
        const int samples = RATE / 1000 * note.msec;
        for (int c = 0; c < samples; c++){
            //  Like a bell: it dies away. Not from or to nothing at once, or it clicks.
            const double at = (double)c / samples;
            const double loud = std::min({1.0, c / (0.004 * RATE), (samples - c) / (0.01 * RATE)}) * std::exp(-3 * at);
            const double angle = 2 * PI * note.hertz * c / RATE;
            sound.push_back((float)(0.55 * loud * (std::sin(angle) + 0.25 * std::sin(2 * angle))));
        }
    }
    return sound;
}


//  The window of AIPlaysAll in front, with this installation in it.
void bring_forward(){
    if (is_embedded()){
        send_instance_command(
            instance_link_name(shared_base_path(), "hub"),
            "open " + QString::fromStdString(current_instance())
        );
        return;
    }
    bring_instance_forward();
}

//  The button on the taskbar blinks until the window is in front.
void blink_taskbar(){
#ifdef _WIN32
    if (is_embedded()){
        FLASHWINFO info = {};
        info.cbSize = sizeof(info);
        info.hwnd = GetAncestor((HWND)embed_parent(), GA_ROOT);
        info.dwFlags = FLASHW_TRAY | FLASHW_TIMERNOFG;
        if (info.hwnd != nullptr && info.hwnd != GetForegroundWindow()){
            FlashWindowEx(&info);
        }
        return;
    }
#endif
    for (QWidget* window : QApplication::topLevelWidgets()){
        if (window->isVisible() && window->windowType() == Qt::Window){
            QApplication::alert(window);
        }
    }
}


//  The card. A click brings AIPlaysAll forward, the cross only closes it.
class Card final : public QWidget{
    static constexpr int WIDTH = 400;
    static constexpr int TEXT_LEFT = 74;
    static constexpr int SHOWN_MS = 15 * 1000;

public:
    Card()
        : QWidget(nullptr,
            Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::WindowDoesNotAcceptFocus
        )
    {
        setAttribute(Qt::WA_ShowWithoutActivating);
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_QuitOnClose, false);
        setWindowTitle("AIPlaysAll");
        setCursor(Qt::PointingHandCursor);
        setMouseTracking(true);
        m_timer.setSingleShot(true);
        connect(&m_timer, &QTimer::timeout, this, &QWidget::hide);
    }

    void show_alert(const Alert& alert, const QString& from){
        m_alert = alert;
        m_from = from;
        setAccessibleName(alert.title + "\n" + alert.text);

        m_small = font();
        m_small.setPixelSize(12);
        m_bold = font();
        m_bold.setPixelSize(17);
        m_bold.setBold(true);
        m_normal = font();
        m_normal.setPixelSize(14);
        int y = 14;
        const auto place = [&](const QFont& type, const QString& text, int room, int gap){
            const QRect box = QFontMetrics(type).boundingRect(
                QRect(0, 0, room, 1000), Qt::TextWordWrap | Qt::AlignLeft, text
            );
            const QRect rect(TEXT_LEFT, y, room, text.isEmpty() ? 0 : box.height());
            y += rect.height() + gap;
            return rect;
        };
        m_from_rect = place(m_small, m_from, WIDTH - TEXT_LEFT - 44, 3);
        m_title_rect = place(m_bold, m_alert.title, WIDTH - TEXT_LEFT - 44, 4);
        m_text_rect = place(m_normal, m_alert.text, WIDTH - TEXT_LEFT - 18, 0);
        setFixedSize(WIDTH, std::max(76, y + 16));

        if (const QScreen* screen = QGuiApplication::primaryScreen()){
            const QRect area = screen->availableGeometry();
            move(area.right() - width() - 16, area.bottom() - height() - 16);
        }
        show();
        raise();
        update();
        m_timer.start(SHOWN_MS);
    }

private:
    QRect cross() const{
        return QRect(width() - 38, 8, 30, 30);
    }

    virtual void paintEvent(QPaintEvent*) override{
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(QColor(255, 255, 255, 60), 1));
        painter.setBrush(QColor(22, 24, 32));
        painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 14, 14);

        paint_icon(painter, QPointF(40, 38));

        const int flags = Qt::TextWordWrap | Qt::AlignLeft;
        painter.setFont(m_small);
        painter.setPen(QColor(255, 255, 255, 140));
        painter.drawText(m_from_rect, flags, m_from);
        painter.setFont(m_bold);
        painter.setPen(Qt::white);
        painter.drawText(m_title_rect, flags, m_alert.title);
        painter.setFont(m_normal);
        painter.setPen(QColor(255, 255, 255, 205));
        painter.drawText(m_text_rect, flags, m_alert.text);

        const QPointF c = QRectF(cross()).center();
        painter.setPen(QPen(QColor(255, 255, 255, m_on_cross ? 240 : 130), 1.8, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(c + QPointF(-5, -5), c + QPointF(5, 5));
        painter.drawLine(c + QPointF(-5, 5), c + QPointF(5, -5));
    }
    void paint_icon(QPainter& painter, const QPointF& c) const{
        const QColor color =
            m_alert.kind == Kind::FOUND ? QColor(0xff, 0xc8, 0x3d) :
            m_alert.kind == Kind::FINISHED ? QColor(0x2e, 0xcc, 0x71) :
            m_alert.kind == Kind::FAILED ? QColor(0xf0, 0x5a, 0x4f) : QColor(0x4c, 0x8d, 0xff);
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawEllipse(c, 20, 20);
        painter.setPen(QPen(QColor(22, 24, 32), 3.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.setBrush(Qt::NoBrush);
        switch (m_alert.kind){
        case Kind::FOUND:{
            //  A sparkle, as the game shows on a shiny.
            QPolygonF sparkle;
            for (int k = 0; k < 8; k++){
                const double r = k % 2 == 0 ? 13 : 4.2;
                const double angle = k * 3.14159265358979 / 4;
                sparkle << c + QPointF(r * std::sin(angle), -r * std::cos(angle));
            }
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(22, 24, 32));
            painter.drawPolygon(sparkle);
            break;
        }
        case Kind::FINISHED:
            painter.drawPolyline(QPolygonF({c + QPointF(-8, 1), c + QPointF(-2, 7), c + QPointF(9, -6)}));
            break;
        case Kind::FAILED:
            painter.drawLine(c + QPointF(-6, -6), c + QPointF(6, 6));
            painter.drawLine(c + QPointF(-6, 6), c + QPointF(6, -6));
            break;
        case Kind::ATTENTION:
            painter.drawLine(c + QPointF(0, -10), c + QPointF(0, 2));
            painter.drawPoint(c + QPointF(0, 9));
            break;
        }
    }

    virtual void mouseReleaseEvent(QMouseEvent* event) override{
        if (!rect().contains(event->position().toPoint())){
            return;
        }
        const bool only_close = event->button() != Qt::LeftButton || cross().contains(event->position().toPoint());
        hide();
        if (!only_close){
            bring_forward();
        }
    }
    virtual void mouseMoveEvent(QMouseEvent* event) override{
        const bool on_cross = cross().contains(event->position().toPoint());
        if (on_cross != m_on_cross){
            m_on_cross = on_cross;
            update();
        }
    }
    //  It stays while the mouse is on it.
    virtual void enterEvent(QEnterEvent*) override{
        m_timer.stop();
    }
    virtual void leaveEvent(QEvent*) override{
        m_on_cross = false;
        update();
        if (isVisible()){
            m_timer.start(SHOWN_MS / 3);
        }
    }

private:
    Alert m_alert;
    QString m_from;
    QFont m_small;
    QFont m_bold;
    QFont m_normal;
    QRect m_from_rect;
    QRect m_title_rect;
    QRect m_text_rect;
    QTimer m_timer;
    bool m_on_cross = false;
};


//  The card and the sounds, made at the first alert. On the main thread only.
class Alerter final : public QObject{
public:
    explicit Alerter(QCoreApplication& app)
        : QObject(&app)
    {
        //  A widget has to go before the application does.
        connect(&app, &QCoreApplication::aboutToQuit, this, [this]{
            m_card.reset();
            m_speakers.reset();
        });
        //  Longer than any tune, also when the speakers have to wake up first.
        m_quiet.setSingleShot(true);
        m_quiet.setInterval(5000);
        m_quiet.callOnTimeout(this, [this]{ m_speakers.reset(); });
    }

    void give(const Alert& alert, bool card, int volume){
        if (card){
            if (m_card == nullptr){
                m_card = std::make_unique<Card>();
            }
            const QString installation = Discord::this_installation();
            m_card->show_alert(alert, installation.isEmpty() ? QString("AIPlaysAll") : "AIPlaysAll - " + installation);
            blink_taskbar();
        }
        if (volume > 0){
            const auto sounds = std::make_shared<ShortSounds>(std::vector<std::vector<float>>{sound_of(tune(alert.kind))});
            sounds->play(0, (uint8_t)std::min(volume, 100));
            m_speakers = std::make_unique<Speakers>(sounds);
            m_quiet.start();
        }
    }

private:
    std::unique_ptr<Speakers> m_speakers;
    QTimer m_quiet;
    std::unique_ptr<Card> m_card;
};

void give(const Alert& alert){
    const PcAlertOption& option = *GlobalSettings::instance().PC_ALERTS;
    const bool card = option.CARD;
    const int volume = option.VOLUME;
    if (QCoreApplication::instance() == nullptr || (!card && volume == 0)){
        return;
    }
    queue_on_main_thread([alert, card, volume]{
        static QPointer<Alerter> alerter;
        if (alerter == nullptr){
            alerter = new Alerter(*QCoreApplication::instance());
        }
        alerter->give(alert, card, volume);
    });
}

}


void message(
    const std::string& title, Fields fields, const std::vector<std::string>& tags,
    const std::string& program
){
    if (is_test_run()){
        return;
    }
    fields.emplace_back("Program:", program);
    const Alert alert = alert_of(title, fields, tags);
    {
        static std::mutex lock;
        static Rules rules;
        std::lock_guard<std::mutex> lg(lock);
        if (!rules.take(alert.kind, QDateTime::currentMSecsSinceEpoch())){
            return;
        }
    }
    give(alert);
}


}



PcAlertOption::~PcAlertOption(){
    TRY.remove_listener(*this);
}
PcAlertOption::PcAlertOption()
    : GroupOption("Messages on this Computer", LockMode::UNLOCK_WHILE_RUNNING)
    , CARD(
        "<b>Show a message in the corner of the screen:</b><br>"
        "When a program finds a shiny, is done, stops by an error or needs you. Not after Stop. "
        "It is also shown without Discord.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , VOLUME(
        "<b>Sound with it, how loud (0 to 100):</b><br>"
        "A shiny, a program that is done and an error each have their own sound. 0: no sound.",
        LockMode::UNLOCK_WHILE_RUNNING,
        60, 0, 100
    )
    , TRY(
        "<b>Try it:</b>",
        "Show a message"
    )
{
    PA_ADD_OPTION(CARD);
    PA_ADD_OPTION(VOLUME);
    PA_ADD_OPTION(TRY);
    TRY.add_listener(*this);
}
void PcAlertOption::on_press(ButtonCell& button){
    PcAlert::give({PcAlert::Kind::FOUND, tr_ui("Shiny found!"), tr_ui("This is an example. Click a message to go to AIPlaysAll.")});
}



namespace{

class Test_PcAlert : public UnitTest{
public:
    Test_PcAlert()
        : UnitTest("AIPlaysAll::PcAlert")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        using namespace PcAlert;
        std::string failures;
        auto check = [&](bool ok, const char* what){
            if (!ok){
                failures += (failures.empty() ? "" : ", ") + std::string(what);
            }
        };

        const Alert shiny = alert_of(
            "Encounter Notification",
            {
                {"Species:", "Ralts"}, {"Shininess:", ":purple_square: Square Shiny :purple_square:"},
                {"Current Session: (Den)", "Encounters: 1,204"}, {"Program:", "Shiny Hunt - Overworld"},
            },
            {"Notifs", "Showcase"}
        );
        check(shiny.kind == Kind::FOUND && shiny.title == tr_ui("Shiny found!"), "a shiny");
        check(shiny.text == "Species: Ralts\nShininess: Square Shiny\nProgram: Shiny Hunt - Overworld", "its text, without what is for Discord");
        check(alert_of("Program Finished", {{"Message:", ""}}, {"Notifs"}).kind == Kind::FINISHED, "a program that is done");
        check(alert_of("Program Stopped (Fatal Error)", {}, {"Notifs"}).kind == Kind::FAILED, "an error");
        check(alert_of("FireRed stopped by an error", {}, {"Programs"}).kind == Kind::FAILED, "an error of a story program");
        check(
            alert_of("Program Stopped (Fatal Error)", {{"Message:", phone_permission_text("adb: device unauthorized.", true).toStdString()}}, {"Notifs"}).title == tr_ui("Look at your phone"),
            "a phone that waits for its owner"
        );
        const Alert cable = alert_of(
            "Program Stopped (Fatal Error)",
            {{"Message:", "The board (COM4) does not answer this computer any more."}, {HELP_FIELD, "1. In English."}, {"Current Session:", "Auto Story"}},
            {"Notifs"}
        );
        const ErrorHelp help = error_help("The board (COM4) does not answer this computer any more.");
        check(cable.title == tr_ui("The program stopped by an error"), "the title of a known error");
        check(cable.text == help.title + "\n" + help.steps.value(0) + "\n" + help.steps.value(1), "a known error says what to do");
        check(
            alert_of("Program Stopped (Fatal Error)", {{"Message:", "Something else."}}, {"Notifs"}).text == "Something else.",
            "another error keeps its own words"
        );
        const Alert full = alert_of("The storage is full", {{"What to do:", "Search `age0`:\n" + std::string(400, 'x')}, {"A:", "1"}, {"B:", "2"}}, {"Stuck"});
        check(full.kind == Kind::ATTENTION && full.title == "The storage is full", "a program that needs the person");
        check(full.text.startsWith("What to do: Search age0:\nxxx") && full.text.count('\n') == 2 && full.text.size() < 200, "no more than fits");

        Rules rules;
        const int64_t start = 1000000;
        check(rules.take(Kind::FAILED, start) && !rules.take(Kind::FAILED, start + 20000), "an error is told once");
        check(rules.take(Kind::FAILED, start + 90000), "the next error is told");
        check(rules.take(Kind::FOUND, start + 91000) && !rules.take(Kind::FINISHED, start + 100000), "the shiny stays when its hunt ends");
        check(rules.take(Kind::FOUND, start + 101000), "a second shiny is told");
        check(rules.take(Kind::FAILED, start + 160000), "an error after a shiny is told");
        check(rules.take(Kind::FINISHED, start + 170000), "a program that is done much later is told");

        const Kind kinds[] = {Kind::FOUND, Kind::FINISHED, Kind::FAILED, Kind::ATTENTION};
        for (Kind kind : kinds){
            const std::vector<float> sound = sound_of(tune(kind));
            const auto [low, high] = std::minmax_element(sound.begin(), sound.end());
            check(sound.size() > 44100 / 4 && *low < -0.3 && *low >= -1 && *high > 0.3 && *high <= 1, "a sound");
        }

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_PcAlert(UnitTestDatabase& database){
    database.add<Test_PcAlert>();
}



}
}
