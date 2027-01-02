/*  AIPlaysAll Phone View
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <memory>
#include <mutex>
#include <QElapsedTimer>
#include <QMouseEvent>
#include <QPainter>
#include <QTimer>
#include <QWidget>
#include "Common/Cpp/Options/BatchOption.h"
#include "Common/Qt/Options/ConfigWidget.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Mobile.h"
#include "AIPlaysAll_PhoneView.h"
#include "AIPlaysAll_PoolThread.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


PhoneViewOption::PhoneViewOption()
    : UiState<PhoneViewOption, ConfigOption>(LockMode::UNLOCK_WHILE_RUNNING)
{}

void hide_phone_views(ConfigOption& options){
    if (PhoneViewOption* view = dynamic_cast<PhoneViewOption*>(&options)){
        view->set_visibility(ConfigOptionState::HIDDEN);
        return;
    }
    if (BatchOption* batch = dynamic_cast<BatchOption*>(&options)){
        for (ConfigOption* option : batch->options()){
            if (option != nullptr){
                hide_phone_views(*option);
            }
        }
    }
}


namespace{

//  The size of the screen of the phone (asked once) and one touch at a time.
struct Touches{
    std::mutex lock;
    int width = 0;
    int height = 0;
};

}


class PhoneViewWidget : public QWidget, public ConfigWidget{
public:
    using ParentState = PhoneViewOption;

    ~PhoneViewWidget(){
        stop();
    }
    PhoneViewWidget(QWidget& parent, PhoneViewOption& value)
        : QWidget(&parent)
        , ConfigWidget(value, *this)
    {
        setMinimumHeight(HEIGHT);
        setMaximumHeight(HEIGHT);
        setCursor(Qt::PointingHandCursor);
        setToolTip(tr_ui("The phone, live. A click is a tap on the phone, a drag is a swipe."));
        m_timer = new QTimer(this);
        m_timer->setInterval(50);
        connect(m_timer, &QTimer::timeout, this, [this]{ poll(); });
    }

protected:
    void showEvent(QShowEvent* event) override{
        QWidget::showEvent(event);
        start();
    }
    void hideEvent(QHideEvent* event) override{
        QWidget::hideEvent(event);
        stop();
    }

    void paintEvent(QPaintEvent*) override{
        QPainter painter(this);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.fillRect(rect(), QColor(16, 16, 18));
        m_target = QRectF();
        if (m_picture.isNull()){
            painter.setPen(QColor(170, 170, 170));
            QString text = m_host.isEmpty()
                ? tr_ui("No picture: no phone is set up yet (Settings, Setup).")
                : tr_ui("Waiting for the picture of the phone...");
            if (!m_error.isEmpty()){
                text += "\n" + mobile_problem(m_error);
            }
            painter.drawText(rect().adjusted(12, 12, -12, -12), Qt::AlignCenter | Qt::TextWordWrap, text);
            return;
        }
        const QSizeF size = QSizeF(m_picture.size()).scaled(QSizeF(width(), height()), Qt::KeepAspectRatio);
        m_target = QRectF((width() - size.width()) / 2, (height() - size.height()) / 2, size.width(), size.height());
        painter.drawImage(m_target, m_picture);
    }

    void mousePressEvent(QMouseEvent* event) override{
        if (event->button() != Qt::LeftButton || !m_target.contains(event->position())){
            return;
        }
        m_from = event->position();
        m_pressing = true;
        m_press_clock.start();
    }
    void mouseReleaseEvent(QMouseEvent* event) override{
        if (event->button() != Qt::LeftButton || !m_pressing){
            return;
        }
        m_pressing = false;
        if (m_target.isEmpty()){
            return;
        }
        const QPointF to = event->position();
        const auto part = [this](const QPointF& at){
            return QPointF(
                std::clamp((at.x() - m_target.x()) / m_target.width(), 0.0, 1.0),
                std::clamp((at.y() - m_target.y()) / m_target.height(), 0.0, 1.0)
            );
        };
        const int ms = (int)m_press_clock.elapsed();
        const bool swipe = std::hypot(to.x() - m_from.x(), to.y() - m_from.y()) > 10;
        touch(part(m_from), part(to), swipe ? std::max(ms, 100) : std::clamp(ms, 60, 1000), swipe);
    }

private:
    void start(){
        if (m_video){
            return;
        }
        GlobalSettings& global = GlobalSettings::instance();
        m_host = QString::fromStdString(std::string(global.MOBILE_HOST)).trimmed();
        m_port = (int)global.MOBILE_PORT.current_value();
        m_token = mobile_token();
        if (!m_host.isEmpty()){
            m_video = std::make_unique<MobileVideo>(m_host, m_port, m_token, 10, 540, true, true);
            m_video->start();
        }
        m_timer->start();
        update();
    }
    void stop(){
        m_timer->stop();
        if (m_video){
            m_video->stop();
            m_video.reset();
        }
    }
    void poll(){
        if (!m_video){
            return;
        }
        QImage picture;
        quint64 serial = 0;
        if (m_video->latest(picture, &serial) && serial != m_serial){
            m_serial = serial;
            m_picture = picture;
            m_error.clear();
            update();
            return;
        }
        const QString error = m_video->error();
        if (error != m_error){
            m_error = error;
            update();
        }
    }
    void touch(QPointF from, QPointF to, int ms, bool swipe){
        if (m_host.isEmpty()){
            return;
        }
        const QString host = m_host;
        const int port = m_port;
        const QString token = m_token;
        const QSize picture = m_picture.size();
        std::shared_ptr<Touches> touches = m_touches;
        //  The agent waits for the phone: not on the thread of the window.
        PoolThread([=]{
            std::lock_guard<std::mutex> lock(touches->lock);
            try{
                const MobileAgent agent(host, port, token, 5000);
                if (touches->width <= 0 || touches->height <= 0){
                    MobileInfo info;
                    if (!agent.info(info) || info.width <= 0 || info.height <= 0){
                        return;
                    }
                    touches->width = info.width;
                    touches->height = info.height;
                }
                //  The size of the screen is that of the phone held upright; a picture wider than high is the phone turned.
                int w = touches->width;
                int h = touches->height;
                if (picture.width() > picture.height() && w < h){
                    std::swap(w, h);
                }
                const auto px = [](double part, int size){
                    return std::clamp((int)std::lround(part * size), 0, size - 1);
                };
                if (swipe){
                    (void)agent.swipe(px(from.x(), w), px(from.y(), h), px(to.x(), w), px(to.y(), h), std::clamp(ms, 50, 3000));
                }else{
                    (void)agent.tap(px(from.x(), w), px(from.y(), h), std::clamp(ms, 60, 3000));
                }
            }catch (...){}
        }).detach();
    }

    static constexpr int HEIGHT = 420;

    QTimer* m_timer = nullptr;
    std::unique_ptr<MobileVideo> m_video;
    QString m_host;
    int m_port = 0;
    QString m_token;
    QImage m_picture;
    quint64 m_serial = 0;
    QString m_error;
    QRectF m_target;
    QPointF m_from;
    bool m_pressing = false;
    QElapsedTimer m_press_clock;
    std::shared_ptr<Touches> m_touches = std::make_shared<Touches>();
};



}

template class RegisterUiStateQtWidget<AIPlaysAll::PhoneViewWidget>;

}
