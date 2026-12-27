/*  AIPlaysAll AI Plays: one button to start a Game Boy game, on the page
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QStandardPaths>

#include <QTimer>
#include <QVBoxLayout>
#include "AIPlaysAll/AIPlaysAll_Language.h"
#include "ClaudePlays_EasyStartWidget.h"

namespace PokemonAutomation{

template class RegisterUiStateQtWidget<AIPlaysAll::ClaudePlays::EasyStartWidget>;

namespace AIPlaysAll{
namespace ClaudePlays{


namespace{

constexpr int MARK = 16;

//  A dot in front of the line: green, it can start; amber, look at this; red, it
//  did not work; blue, begin here. (Drawn: a sign of a font looks different on
//  every computer.)
QPixmap make_mark(EasyStartOption::Status::Kind kind, double ratio){
    using Kind = EasyStartOption::Status::Kind;
    QPixmap pixmap(QSize(MARK, MARK) * ratio);
    pixmap.setDevicePixelRatio(ratio);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);
    painter.setBrush(
        kind == Kind::READY ? QColor(0x35, 0xa8, 0x62)
        : kind == Kind::WARNING ? QColor(0xe6, 0x9a, 0x1f)
        : kind == Kind::FAILED ? QColor(0xd9, 0x4a, 0x42)
        : QColor(0x3a, 0x86, 0xd8)
    );
    painter.drawEllipse(QRectF(1, 1, MARK - 2, MARK - 2));
    painter.setPen(QPen(Qt::white, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    switch (kind){
    case Kind::READY:
        painter.drawPolyline(QPolygonF({QPointF(4.8, 8.4), QPointF(7.2, 10.8), QPointF(11.4, 5.6)}));
        break;
    case Kind::WARNING:
        painter.drawLine(QPointF(8, 4.4), QPointF(8, 8.8));
        painter.drawPoint(QPointF(8, 11.6));
        break;
    case Kind::FAILED:
        painter.drawLine(QPointF(5.6, 5.6), QPointF(10.4, 10.4));
        painter.drawLine(QPointF(10.4, 5.6), QPointF(5.6, 10.4));
        break;
    case Kind::NOTHING:
        painter.drawPolyline(QPolygonF({QPointF(6.6, 4.8), QPointF(9.8, 8), QPointF(6.6, 11.2)}));
        break;
    }
    return pixmap;
}

}   //  namespace


EasyStartWidget::~EasyStartWidget(){
    m_value.remove_listener(*this);
    delete m_content.data();
}
EasyStartWidget::EasyStartWidget(QWidget& parent, EasyStartOption& value)
    : QWidget(&parent)
    , ConfigWidget(value, *this)
    , m_value(value)
    , m_content(new QWidget(this))
    , m_button(new QPushButton(m_content))
    , m_mark(new QLabel(m_content))
    , m_text(new QLabel(m_content))
    , m_timer(new QTimer(this))
{
    m_content->setProperty("backgroundContainer", true);
    QVBoxLayout* layout = new QVBoxLayout(m_content);
    layout->setContentsMargins(0, 4, 0, 8);
    layout->setSpacing(8);

    m_button->setObjectName(QStringLiteral("ppEasyStart"));
    {
        QFont font = m_button->font();
        font.setBold(true);
        m_button->setFont(font);
    }
    m_button->setMinimumHeight(40);
    m_button->setCursor(Qt::PointingHandCursor);
    m_button->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    layout->addWidget(m_button, 0, Qt::AlignLeft);

    QHBoxLayout* line = new QHBoxLayout();
    line->setContentsMargins(0, 0, 0, 0);
    line->setSpacing(8);
    m_mark->setFixedSize(MARK, MARK + 2);
    line->addWidget(m_mark, 0, Qt::AlignTop);
    m_text->setObjectName(QStringLiteral("ppEasyStartText"));
    m_text->setWordWrap(true);
    //  (The name of a file is in it.)
    m_text->setTextFormat(Qt::PlainText);
    line->addWidget(m_text, 1);
    layout->addLayout(line);

    QVBoxLayout* own = new QVBoxLayout(this);
    own->setContentsMargins(0, 0, 0, 0);
    own->addWidget(m_content);
    go_to_the_top(parent);

    EasyStartWidget::update_value();

    connect(m_button, &QPushButton::clicked, this, [this]{
        ask_for_file();
    });
    m_timer->setInterval(700);
    connect(m_timer, &QTimer::timeout, this, [this]{
        if (m_text->isVisible()){
            keep_in_sight();
            update_value();
        }
    });
    m_timer->start();
    value.add_listener(*this);
}

void EasyStartWidget::go_to_the_top(QWidget& page){
    if (!m_value.has_console()){
        return;
    }
    //  populate_panel_widget() (PanelElements.cpp): the console is in this list
    //  already when the options are made.
    QWidget* list = page.findChild<QWidget*>(QStringLiteral("backgroundScrollContents"));
    QVBoxLayout* places = list == nullptr ? nullptr : qobject_cast<QVBoxLayout*>(list->layout());
    if (places == nullptr || places->count() == 0){
        return;
    }
    layout()->removeWidget(m_content);
    places->insertWidget(0, m_content);
}


void EasyStartWidget::keep_in_sight(){
    if (m_value.has_console()){
        return;
    }
    QWidget* widget = parentWidget();
    while (widget != nullptr && qobject_cast<QScrollArea*>(widget) == nullptr){
        widget = widget->parentWidget();
    }
    if (widget == nullptr){
        return;
    }
    const int seen = static_cast<QScrollArea*>(widget)->viewport()->width() - 12;
    const int hidden = std::clamp(width() - seen, 0, std::max(width() - m_button->sizeHint().width(), 0));
    if (layout()->contentsMargins().right() != hidden){
        layout()->setContentsMargins(0, 0, hidden, 0);
    }
}

void EasyStartWidget::update_value(){
    const EasyStartOption::Status status = m_value.status();
    const QString button = m_value.file().empty()
        ? tr_ui("Choose your game file...")
        : tr_ui("Choose another game file...");
    if (m_button->text() != button){
        m_button->setText(button);
    }
    m_button->setEnabled(!m_value.running() && has_built_in_emulator());
    const QString text = QString::fromStdString(status.text);
    if (m_text->text() != text || m_mark->pixmap().isNull()){
        m_text->setText(text);
        m_mark->setPixmap(make_mark(status.kind, devicePixelRatioF()));
    }
}
void EasyStartWidget::on_config_value_changed(void*){
    QMetaObject::invokeMethod(this, [this]{
        update_value();
    }, Qt::QueuedConnection);
}
void EasyStartWidget::on_program_state_changed(bool){
    //  Only the button is locked: the line stays readable.
    QMetaObject::invokeMethod(this, [this]{
        update_value();
    }, Qt::QueuedConnection);
}

void EasyStartWidget::ask_for_file(){
    const std::string now = m_value.file();
    const QString start = now.empty()
        ? QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)
        : QString::fromStdString(now);
    const QString path = QFileDialog::getOpenFileName(
        window(),
        tr_ui("Open a Game Boy game"),
        start,
        tr_ui("Game Boy, Game Boy Color and Game Boy Advance games") + " (*.gb *.gbc *.gba);;" +
            tr_ui("All files") + " (*)"
    );
    if (!path.isEmpty()){
        m_value.choose(path.toStdString());
    }
    update_value();
}



}
}
}
