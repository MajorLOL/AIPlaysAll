/*  AIPlaysAll Auto Story of the DS games: the picture of the DS
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stdint.h>
#include <algorithm>
#include <cmath>
#include <vector>
#include <QElapsedTimer>
#include <QImage>
#include <QPainter>
#include <QTimer>
#include <QWidget>
#include "Common/Qt/Options/ConfigWidget.h"
#include "AIPlaysAll/AIPlaysAll_Language.h"
#include "DsStory_Emulator.h"
#include "DsStory_Screen.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{


DsScreenOption::DsScreenOption(int height)
    : UiState<DsScreenOption, ConfigOption>(LockMode::UNLOCK_WHILE_RUNNING)
    , m_height(height)
    , m_feed(std::make_shared<PictureFeed>())
{}
DsScreenOption::~DsScreenOption() = default;


class DsScreenWidget : public QWidget, public ConfigWidget{
public:
    using ParentState = DsScreenOption;

    DsScreenWidget(QWidget& parent, DsScreenOption& value)
        : QWidget(&parent)
        , ConfigWidget(value, *this)
        , m_feed(value.feed())
    {
        setFixedHeight(value.height());
        setMinimumWidth(value.height() * (int)DsConsole::WIDTH / (int)DsConsole::HEIGHT);
        m_timer = new QTimer(this);
        m_timer->setTimerType(Qt::PreciseTimer);
        connect(m_timer, &QTimer::timeout, this, [this]{ poll(); });
    }

protected:
    void showEvent(QShowEvent* event) override{
        QWidget::showEvent(event);
        m_timer->start(LIVE_MS);
        m_since_new.start();
        poll();
    }
    void hideEvent(QHideEvent* event) override{
        QWidget::hideEvent(event);
        m_timer->stop();
    }

    void paintEvent(QPaintEvent*) override{
        QPainter painter(this);
        painter.fillRect(rect(), QColor(16, 16, 18));
        if (m_picture.size() != DsConsole::WIDTH * DsConsole::HEIGHT){
            painter.setPen(QColor(170, 170, 170));
            painter.drawText(
                rect().adjusted(12, 12, -12, -12), Qt::AlignCenter | Qt::TextWordWrap,
                tr_ui("The two screens of the DS come here when the program runs.")
            );
            return;
        }

        //  The pixels of a DS are large here. Smooth scaling alone makes them a
        //  blur, and without it some are wider than others. So first to the next
        //  whole number of times, sharp, and from there to the size, smooth.
        const QImage picture(
            reinterpret_cast<const uchar*>(m_picture.data()),
            (int)DsConsole::WIDTH, (int)DsConsole::HEIGHT, (int)DsConsole::WIDTH * 4, QImage::Format_RGB32
        );
        const QSizeF size = QSizeF(picture.size()).scaled(QSizeF(width(), height()), Qt::KeepAspectRatio);
        const QRectF target((width() - size.width()) / 2, (height() - size.height()) / 2, size.width(), size.height());
        const double scale = size.height() * devicePixelRatioF() / (double)picture.height();
        const int times = std::clamp((int)std::ceil(scale - 0.01), 1, 8);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.drawImage(target, picture.scaled(picture.size() * times, Qt::IgnoreAspectRatio, Qt::FastTransformation));
    }

private:
    void poll(){
        //  Shown, but scrolled away, or behind the other pages.
        if (visibleRegion().isEmpty()){
            return;
        }
        if (m_feed->newer(m_serial, m_picture)){
            m_since_new.start();
            if (m_timer->interval() != LIVE_MS){
                m_timer->start(LIVE_MS);
            }
            update();
        }else if (m_since_new.elapsed() > 2000 && m_timer->interval() != IDLE_MS){
            m_timer->start(IDLE_MS);
        }
    }

private:
    static constexpr int LIVE_MS = 16;
    static constexpr int IDLE_MS = 200;

    std::shared_ptr<PictureFeed> m_feed;
    QTimer* m_timer = nullptr;
    QElapsedTimer m_since_new;
    uint64_t m_serial = 0;
    std::vector<uint32_t> m_picture;
};


}
}

template class RegisterUiStateQtWidget<AIPlaysAll::DsStory::DsScreenWidget>;

}
