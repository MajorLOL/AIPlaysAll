/*  AIPlaysAll: the agent of the Raspberry Pi on the page of the updates
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Common/Compiler.h"
#include <atomic>
#include <memory>
#include <thread>
#include <QElapsedTimer>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStringList>
#include <QTimer>
#include <QVBoxLayout>
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Mobile.h"
#include "AIPlaysAll_Theme.h"
#include "AIPlaysAll_PiAgentUpdate.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


PiAgentAddress saved_pi_agent(){
    PiAgentAddress address;
    GlobalSettings& settings = GlobalSettings::instance();
    address.host = QString::fromStdString(std::string(settings.MOBILE_HOST)).trimmed();
    address.port = (int)settings.MOBILE_PORT.current_value();
    address.token = mobile_token().trimmed();
    return address;
}


namespace{

//  How long a question to the Pi may take, how often it is asked while it
//  updates, and how long an update may take at most (git and the installer
//  on a Pi 3 or 4: a few minutes).
const int ASK_LIMIT_MS = 4000;
const int POLL_EVERY_MS = 5000;
const qint64 UPDATE_LIMIT_MS = 15 * 60 * 1000;
//  Before this, an update that does not run (yet) is not a failure: the Pi
//  starts the service of root without waiting for it.
const qint64 UPDATE_SETTLE_MS = 30 * 1000;

//  One question to the Pi, answered in another thread; the page reads it
//  from a timer (the window never waits for the network).
struct PiAnswer{
    std::atomic<bool> done{false};
    bool reached = false;
    QString version;
    QStringList features;
    QString error;
    //  Of an update: started, and how it goes.
    bool started = false;
    bool state_known = false;
    bool running = false;
    QString log;
};

QString newest(){
    return QString::fromLatin1(NEWEST_AGENT);
}

//  The last lines of the log of the update, for the page.
QString log_tail(const QString& log, int lines){
    QStringList list = log.trimmed().split('\n', Qt::SkipEmptyParts);
    while (list.size() > lines){
        list.removeFirst();
    }
    return list.join('\n').toHtmlEscaped().replace("\n", "<br>");
}


class PiAgentSection : public QObject{
public:
    PiAgentSection(QWidget& parent, QLabel* status, QPushButton* button, const PiAgentAddress& address)
        : QObject(&parent)
        , m_status(status)
        , m_button(button)
        , m_address(address)
        , m_where(address.host + ":" + QString::number(address.port))
    {
        const ThemeColors& theme = theme_colors();
        m_warning = theme.warning.name();
        m_danger = theme.danger.name();
        m_ok = theme.ok.name();
        m_timer.setInterval(200);
        connect(&m_timer, &QTimer::timeout, this, [this]{ step(); });
        connect(m_button, &QPushButton::clicked, this, [this]{ pressed(); });
        ask();
    }

private:
    enum class Stage{
        IDLE,       //  the answer is on the page
        ASKING,     //  which agent the Pi runs
        STARTING,   //  the request to update
        UPDATING,   //  the Pi updates: asked every few seconds
    };

    void show(const QString& html, const QString& color = QString()){
        m_status->setText(color.isEmpty() ? html : "<span style=\"color: " + color + "\">" + html + "</span>");
    }

    //  Asks in a thread of its own. "update": also start the update first,
    //  or (while it runs) ask how it goes.
    void launch(Stage stage){
        m_stage = stage;
        std::shared_ptr<PiAnswer> answer = std::make_shared<PiAnswer>();
        m_answer = answer;
        const PiAgentAddress address = m_address;
        std::thread([answer, address, stage]{
            const MobileAgent agent(address.host, address.port, address.token, ASK_LIMIT_MS);
            try{
                if (stage == Stage::STARTING){
                    answer->started = agent.update_agent(&answer->error);
                }else{
                    answer->reached = agent.ping_version(answer->version, answer->features, &answer->error);
                    if (stage == Stage::UPDATING){
                        //  While the agent restarts this does not answer: no matter.
                        answer->state_known = agent.update_state(answer->running, answer->log, nullptr);
                    }
                }
            }catch (...){
                answer->error = "the question to the Pi failed";
            }
            answer->done.store(true, std::memory_order_release);
        }).detach();
        m_button->setEnabled(false);
        m_timer.start();
    }

    void ask(){
        show(tr_ui("Asking the Raspberry Pi at %1 which agent it runs...").arg(m_where.toHtmlEscaped()));
        launch(Stage::ASKING);
    }

    void pressed(){
        if (m_stage != Stage::IDLE){
            return;
        }
        if (!m_behind){
            ask();
            return;
        }
        if (m_address.token.isEmpty()){
            show(tr_ui("No token of the Pi is saved, so it cannot be asked to update. Type the token in the setup of the phone."), m_danger);
            return;
        }
        show(tr_ui("Asking the Pi to update its agent to %1...").arg(newest()));
        launch(Stage::STARTING);
    }

    void step(){
        std::shared_ptr<PiAnswer> answer = m_answer;
        if (!answer || !answer->done.load(std::memory_order_acquire)){
            return;
        }
        m_answer.reset();
        m_timer.stop();
        switch (m_stage){
        case Stage::ASKING:
            asked(*answer);
            return;
        case Stage::STARTING:
            started(*answer);
            return;
        case Stage::UPDATING:
            updating(*answer);
            return;
        case Stage::IDLE:
            return;
        }
    }

    void idle(const QString& button){
        m_stage = Stage::IDLE;
        m_button->setText(button);
        m_button->setEnabled(true);
    }

    void asked(const PiAnswer& answer){
        m_behind = false;
        if (!answer.reached){
            show(tr_ui("The Raspberry Pi at %1 does not answer: %2. Is it on, and in the same network?").arg(
                m_where.toHtmlEscaped(), answer.error.toHtmlEscaped()
            ), m_danger);
            idle(tr_ui("Ask the Pi again"));
            return;
        }
        const QString version = answer.version.toHtmlEscaped();
        if (older_agent(answer.version, "0.5.0") || !answer.features.contains("update")){
            show(tr_ui(
                "The Pi runs agent %1; this build expects %2. This agent is too old to update itself: "
                "set the Pi up again (Setup, Raspberry Pi, prepare a new SD card)."
            ).arg(version, newest()), m_danger);
            idle(tr_ui("Ask the Pi again"));
            return;
        }
        if (older_agent(answer.version, newest())){
            m_behind = true;
            show(tr_ui(
                "<b>The Pi is behind:</b> it runs agent %1, and this build expects %2. "
                "Without the newer agent some things are slower or missing."
            ).arg(version, newest()), m_warning);
            idle(tr_ui("Update the Pi to %1").arg(newest()));
            return;
        }
        if (older_agent(newest(), answer.version)){
            show(tr_ui("The Pi runs agent %1, newer than the %2 that this build expects. Update AIPlaysAll above.").arg(
                version, newest()
            ));
        }else{
            show(tr_ui("The Pi runs agent %1, the version this build expects.").arg(version), m_ok);
        }
        idle(tr_ui("Ask the Pi again"));
    }

    void started(const PiAnswer& answer){
        if (!answer.started){
            show(tr_ui("The Pi could not start the update: %1").arg(answer.error.toHtmlEscaped()), m_danger);
            idle(tr_ui("Update the Pi to %1").arg(newest()));
            return;
        }
        global_logger_tagged().log(
            "Updates: the agent on the Pi at " + m_where.toStdString() + " is being updated to " + std::string(NEWEST_AGENT) + ".",
            COLOR_BLUE
        );
        m_since.start();
        m_seen_running = false;
        m_button->setText(tr_ui("Updating..."));
        show(tr_ui("The Pi is updating its agent to %1. This takes a few minutes; the phone is back after that.").arg(newest()));
        QTimer::singleShot(POLL_EVERY_MS, this, [this]{ launch(Stage::UPDATING); });
        m_stage = Stage::UPDATING;
    }

    void updating(const PiAnswer& answer){
        const qint64 elapsed = m_since.elapsed();
        if (answer.reached && !older_agent(answer.version, newest())){
            global_logger_tagged().log("Updates: the Pi runs agent " + answer.version.toStdString() + " now.", COLOR_BLUE);
            m_behind = false;
            show(tr_ui("Done: the Pi runs agent %1 now.").arg(answer.version.toHtmlEscaped()), m_ok);
            idle(tr_ui("Ask the Pi again"));
            return;
        }
        if (answer.state_known && answer.running){
            m_seen_running = true;
        }
        //  The update ended (it ran, or it should have started by now), and
        //  the agent that answers is still the old one.
        const bool ended = answer.state_known && !answer.running && (m_seen_running || elapsed > UPDATE_SETTLE_MS);
        if (ended && answer.reached){
            show(tr_ui("The update on the Pi ended, but it still runs agent %1. The end of its log:").arg(
                answer.version.toHtmlEscaped()
            ) + "<br><tt>" + log_tail(answer.log, 4) + "</tt>", m_danger);
            idle(tr_ui("Update the Pi to %1").arg(newest()));
            return;
        }
        if (elapsed > UPDATE_LIMIT_MS){
            show(tr_ui(
                "The Pi did not finish in %1 minutes. Turn it off and on again, then ask it again here."
            ).arg(UPDATE_LIMIT_MS / 60000), m_danger);
            idle(tr_ui("Ask the Pi again"));
            m_behind = false;
            return;
        }
        QString line = tr_ui("The Pi is updating its agent to %1 (%2 s). This takes a few minutes; the phone is back after that.").arg(
            newest(), QString::number(elapsed / 1000)
        );
        if (answer.state_known && !answer.log.trimmed().isEmpty()){
            line += "<br><tt>" + log_tail(answer.log, 1) + "</tt>";
        }
        show(line);
        QTimer::singleShot(POLL_EVERY_MS, this, [this]{ launch(Stage::UPDATING); });
    }

    QLabel* m_status;
    QPushButton* m_button;
    const PiAgentAddress m_address;
    const QString m_where;
    QString m_warning;
    QString m_danger;
    QString m_ok;
    QTimer m_timer;
    Stage m_stage = Stage::IDLE;
    std::shared_ptr<PiAnswer> m_answer;
    bool m_behind = false;
    bool m_seen_running = false;
    QElapsedTimer m_since;
};


}


void add_pi_agent_update(QWidget& parent, QVBoxLayout* layout, const PiAgentAddress& address){
    if (address.host.isEmpty()){
        return;
    }
    QLabel* text = new QLabel(tr_ui(
        "<b>Raspberry Pi.</b> The phone plays through the agent on its Raspberry Pi, and each build "
        "of AIPlaysAll expects its own version of it. The button updates the Pi to the agent of this "
        "build, straight from GitHub; nothing has to be typed on the Pi."
    ), &parent);
    text->setTextFormat(Qt::RichText);
    text->setWordWrap(true);
    layout->addWidget(text);

    QHBoxLayout* row = new QHBoxLayout();
    row->setSpacing(12);
    layout->addLayout(row);
    QPushButton* button = new QPushButton(tr_ui("Ask the Pi again"), &parent);
    button->setObjectName("ppAboutPiAgentButton");
    row->addWidget(button, 0, Qt::AlignTop);
    QLabel* status = new QLabel(&parent);
    status->setObjectName("ppAboutPiAgentStatus");
    status->setTextFormat(Qt::RichText);
    status->setWordWrap(true);
    status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    row->addWidget(status, 1);

    new PiAgentSection(parent, status, button, address);
}



}
}
