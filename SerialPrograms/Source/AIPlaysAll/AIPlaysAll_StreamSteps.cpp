/*  AIPlaysAll Stream: the tab "Steps" of the panel Twitch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What a user does once to connect Twitch's chat and the stream, as numbered
 *  steps. Each step says whether it is done (green), is the next one (the
 *  accent), went wrong (red, with why), or is optional; it is checked again
 *  twice a second, so a step turns green as soon as it is done. Where it
 *  helps, a step has its own field or button (the password, the channel,
 *  the token, the test), so nothing has to be looked up in another tab.
 *
 */

#include <algorithm>
#include <initializer_list>
#include <vector>
#include <QDesktopServices>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QStyle>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_TwitchChannel.h"
#include "AIPlaysAll_TwitchStream.h"
#include "AIPlaysAll_DirectStream.h"
#include "AIPlaysAll_StreamPanel.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace StreamPanel{

namespace{

enum class StepState{
    TODO,       //  not done, and not the next one
    NEXT,       //  the first one that is not done
    DONE,
    PROBLEM,    //  tried, and it went wrong
    OPTIONAL_STEP,
};

struct StepStatus{
    StepState state = StepState::TODO;
    //  A line under the step: what was seen (translated).
    QString note;
};

std::vector<StepStatus> twitch_steps(){
    std::vector<StepStatus> out(5);
    const Twitch::TwitchStreamOption& settings = Twitch::global_twitch_settings();
    const QString channel = QString::fromStdString((std::string)settings.CHANNEL).trimmed();

    //  1. The channel.
    if (!channel.isEmpty()){
        out[0].state = StepState::DONE;
    }

    //  2. The token (optional: without one the chat is only read). Green only
    //  once a test with this token passed: a saved token can be a wrong one.
    if (!Twitch::twitch_token().empty()){
        switch (last_twitch_test()){
        case 1:
            out[1].state = StepState::DONE;
            break;
        case 0:
            out[1].state = StepState::PROBLEM;
            out[1].note = tr_ui("Twitch does not accept this token. Make sure you pasted the token itself (not the Client ID or the Client Secret), and save it again.");
            break;
        default:
            out[1].note = tr_ui("A token is saved: the test checks it.");
            break;
        }
    }else{
        out[1].note = tr_ui("Without a token the chat is only read, and AIPlaysAll says nothing in it.");
    }

    //  3. The test.
    switch (last_twitch_test()){
    case 1:
        out[2].state = StepState::DONE;
        break;
    case 0:
        out[2].state = StepState::PROBLEM;
        out[2].note = tr_ui("The test failed: the tab Debug says why and what to do.");
        break;
    default:
        break;
    }

    //  4. The stream key (the stream goes to Twitch without OBS).
    if (!DirectStream::stream_key().isEmpty()){
        out[3].state = StepState::DONE;
    }

    //  5. The chat may deviate (optional).
    out[4].state = settings.CHAT_DETOURS ? StepState::DONE : StepState::OPTIONAL_STEP;
    return out;
}

//  The first step that is not done becomes the next one.
void mark_next(std::vector<StepStatus>& steps){
    for (StepStatus& step : steps){
        if (step.state == StepState::TODO){
            step.state = StepState::NEXT;
            return;
        }
        if (step.state == StepState::PROBLEM){
            return;
        }
    }
}


//  One card.
class StepCard{
public:
    StepCard(QWidget* page, QVBoxLayout* layout, int number, const char* title, const char* text)
        : m_number(number)
    {
        m_card = new QFrame(page);
        m_card->setObjectName("ppCard");
        QHBoxLayout* row = new QHBoxLayout(m_card);
        row->setContentsMargins(12, 10, 12, 10);
        row->setSpacing(12);

        m_mark = new QLabel(m_card);
        m_mark->setObjectName("ppCardTitle");
        m_mark->setFixedWidth(28);
        m_mark->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
        QFont big = m_mark->font();
        big.setBold(true);
        big.setPointSizeF(big.pointSizeF() * 1.3);
        m_mark->setFont(big);
        row->addWidget(m_mark);

        QVBoxLayout* column = new QVBoxLayout();
        column->setSpacing(6);
        QLabel* title_label = new QLabel(title, m_card);
        title_label->setObjectName("ppCardTitle");
        title_label->setWordWrap(true);
        QFont bold = title_label->font();
        bold.setBold(true);
        title_label->setFont(bold);
        column->addWidget(title_label);
        QLabel* text_label = new QLabel(text, m_card);
        text_label->setObjectName("ppCardText");
        text_label->setWordWrap(true);
        text_label->setTextFormat(Qt::RichText);
        column->addWidget(text_label);
        m_note = new QLabel(m_card);
        m_note->setObjectName("ppAssistantSmall");
        m_note->setWordWrap(true);
        m_note->setTextFormat(Qt::PlainText);
        m_note->setVisible(false);
        column->addWidget(m_note);
        m_extra = new QVBoxLayout();
        m_extra->setSpacing(6);
        column->addLayout(m_extra);
        row->addLayout(column, 1);
        layout->addWidget(m_card);
        set(StepStatus());
    }

    QWidget* card() const{ return m_card; }
    //  A field or a row of buttons under the text.
    void add(QWidget* widget){ m_extra->addWidget(widget); }
    void add(QLayout* row){ m_extra->addLayout(row); }

    void set(const StepStatus& status){
        QString kind;
        QString mark = QString::number(m_number);
        switch (status.state){
        case StepState::DONE:
            kind = "done";
            mark = QString(QChar(0x2713));
            break;
        case StepState::NEXT:
            kind = "ask";
            break;
        case StepState::PROBLEM:
            kind = "problem";
            mark = "!";
            break;
        default:
            break;
        }
        m_mark->setText(mark);
        if (m_card->property("kind").toString() != kind){
            m_card->setProperty("kind", kind);
            m_card->style()->unpolish(m_card);
            m_card->style()->polish(m_card);
        }
        QString note = status.note;
        if (status.state == StepState::OPTIONAL_STEP && note.isEmpty()){
            note = tr_ui("Optional.");
        }
        if (m_note->text() != note){
            m_note->setText(note);
        }
        m_note->setVisible(!note.isEmpty());
    }

private:
    int m_number;
    QFrame* m_card;
    QLabel* m_mark;
    QLabel* m_note;
    QVBoxLayout* m_extra;
};


QWidget* steps_page(QWidget* parent, QVBoxLayout*& layout, const char* intro){
    QScrollArea* scroll = new QScrollArea(parent);
    scroll->setObjectName("ppStreamPanel");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setMinimumSize(720, 520);
    QWidget* page = new QWidget(scroll);
    layout = new QVBoxLayout(page);
    layout->setContentsMargins(4, 4, 12, 4);
    layout->setSpacing(10);
    scroll->setWidget(page);
    QLabel* text = new QLabel(intro, page);
    text->setObjectName("ppCardText");
    text->setWordWrap(true);
    layout->addWidget(text);
    return scroll;
}

QPushButton* step_button(QWidget* parent, const char* text, bool primary = false){
    QPushButton* out = new QPushButton(text, parent);
    out->setObjectName(primary ? "ppPrimary" : "ppSecondary");
    out->setCursor(Qt::PointingHandCursor);
    return out;
}

QHBoxLayout* button_row(std::initializer_list<QWidget*> widgets){
    QHBoxLayout* row = new QHBoxLayout();
    row->setSpacing(8);
    for (QWidget* widget : widgets){
        row->addWidget(widget);
    }
    row->addStretch(1);
    return row;
}

//  A field with Save. "save" gets what was typed (not empty).
QLineEdit* saving_field(StepCard& step, QWidget* parent, const char* placeholder, bool secret, std::function<void(const QString&)> save){
    QLineEdit* field = new QLineEdit(parent);
    field->setObjectName("ppAssistantField");
    field->setPlaceholderText(placeholder);
    if (secret){
        field->setEchoMode(QLineEdit::Password);
    }
    QPushButton* button = step_button(parent, "Save");
    QHBoxLayout* row = new QHBoxLayout();
    row->setSpacing(8);
    row->addWidget(field, 1);
    row->addWidget(button);
    step.add(row);
    const auto save_now = [field, save, secret]{
        const QString value = field->text().trimmed();
        if (value.isEmpty()){
            return;
        }
        if (secret){
            field->clear();
        }
        save(value);
    };
    QObject::connect(button, &QPushButton::clicked, field, [save_now](bool){ save_now(); });
    QObject::connect(field, &QLineEdit::returnPressed, field, save_now);
    return field;
}

//  "Log in with Twitch": the device code flow. Twitch gives a code; the user
//  approves it on twitch.tv/activate (logged in with the account that answers),
//  and the token comes here without copying anything. Needs the Client ID of
//  an app of the type Public.
class DeviceLogin : public QObject{
public:
    DeviceLogin(QWidget* page, StepCard& step)
        : QObject(page)
    {
        //  The Client ID of the user's own app: the field stays, with the
        //  saved one in it, so that a wrong one can be changed (MajorLOL, 11
        //  December 2026: once saved, the field was gone). The note only
        //  while none is saved.
        m_client_note = new QLabel(tr_ui(
            "Once: the Client ID of a Twitch app of the type Public. On dev.twitch.tv/console: Register Your "
            "Application, name AIPlaysAll, OAuth Redirect URL http://localhost, Category Chat Bot, Client Type "
            "Public. Copy its Client ID (never the Client Secret) and save it here."
        ), page);
        m_client_note->setObjectName("ppAssistantSmall");
        m_client_note->setWordWrap(true);
        step.add(m_client_note);
        m_client_field = new QLineEdit(page);
        m_client_field->setObjectName("ppAssistantField");
        m_client_field->setPlaceholderText(tr_ui("Client ID of your Twitch app"));
        m_client_save = step_button(page, "Save");
        QPushButton* console = step_button(page, "Open dev.twitch.tv/console");
        QHBoxLayout* client_row = new QHBoxLayout();
        client_row->setSpacing(8);
        client_row->addWidget(m_client_field, 1);
        client_row->addWidget(m_client_save);
        client_row->addWidget(console);
        step.add(client_row);
        m_client_widgets = {m_client_field, m_client_save, console};
        m_client_field->setText(QString::fromStdString(Twitch::twitch_client_id()));
        //  Changed in the tab Settings meanwhile: shown here too.
        QTimer* follow = new QTimer(this);
        follow->setInterval(1000);
        connect(follow, &QTimer::timeout, this, [this]{
            const QString saved = QString::fromStdString(Twitch::twitch_client_id());
            if (!m_client_field->hasFocus() && m_client_field->text() != saved){
                m_client_field->setText(saved);
            }
        });
        follow->start();

        m_login = step_button(page, "Log in with Twitch", true);
        m_again = step_button(page, "Open twitch.tv/activate again");
        m_cancel = step_button(page, "Cancel");
        step.add(button_row({m_login, m_again, m_cancel}));
        m_code = new QLabel(page);
        m_code->setObjectName("ppAssistantTitle");
        m_code->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_state = new QLabel(page);
        m_state->setObjectName("ppAssistantSmall");
        m_state->setWordWrap(true);
        step.add(m_code);
        step.add(m_state);

        m_poll.setSingleShot(true);
        connect(&m_poll, &QTimer::timeout, this, [this]{ poll(); });
        connect(m_client_save, &QPushButton::clicked, this, [this](bool){ save_client_id(); });
        connect(m_client_field, &QLineEdit::returnPressed, this, [this]{ save_client_id(); });
        connect(console, &QPushButton::clicked, this, [](bool){
            QDesktopServices::openUrl(QUrl("https://dev.twitch.tv/console/apps/create"));
        });
        connect(m_login, &QPushButton::clicked, this, [this](bool){ start(); });
        connect(m_again, &QPushButton::clicked, this, [this](bool){
            QDesktopServices::openUrl(QUrl(m_url));
        });
        connect(m_cancel, &QPushButton::clicked, this, [this](bool){
            stop(tr_ui("Cancelled."));
        });
        draw();
    }

private:
    void draw(){
        const bool has_client = !Twitch::twitch_client_id().empty();
        const bool waiting = !m_device_code.isEmpty();
        m_client_note->setVisible(!has_client);
        m_login->setEnabled(has_client && !waiting);
        m_again->setVisible(waiting);
        m_cancel->setVisible(waiting);
        m_code->setVisible(waiting);
        m_state->setVisible(!m_state->text().isEmpty());
    }
    void say(const QString& text){
        m_state->setText(text);
        draw();
    }
    void save_client_id(){
        const QString value = m_client_field->text().trimmed().toLower();
        if (value.isEmpty()){
            if (!Twitch::twitch_client_id().empty()){
                Twitch::global_twitch_settings().CLIENT_ID.set(std::string());
                Twitch::save_global_twitch_settings();
                say(tr_ui("The Client ID is removed."));
            }
            return;
        }
        //  A Client ID is 30 letters and digits; a token pasted here by
        //  mistake looks the same, but is the saved token.
        if (value == QString::fromStdString(Twitch::twitch_token()).toLower()){
            say(tr_ui("This is the saved token, not the Client ID. The Client ID is on dev.twitch.tv/console, under Manage of your app."));
            return;
        }
        Twitch::global_twitch_settings().CLIENT_ID.set(value.toStdString());
        Twitch::save_global_twitch_settings();
        m_client_field->setText(value);
        say(tr_ui("The Client ID is saved. Now press Log in with Twitch."));
    }
    void stop(const QString& text){
        m_poll.stop();
        m_device_code.clear();
        say(text);
    }
    QNetworkReply* post(const char* url, const QList<QPair<QString, QString>>& fields){
        QNetworkRequest request{QUrl(QString::fromLatin1(url))};
        request.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");
        request.setTransferTimeout(10000);
        QByteArray body;
        for (const auto& field : fields){
            if (!body.isEmpty()){
                body += '&';
            }
            body += QUrl::toPercentEncoding(field.first) + '=' + QUrl::toPercentEncoding(field.second);
        }
        return m_network.post(request, body);
    }

    void start(){
        m_client_id = QString::fromStdString(Twitch::twitch_client_id());
        if (m_client_id.isEmpty()){
            draw();
            return;
        }
        say(tr_ui("Asking Twitch for a code..."));
        m_login->setEnabled(false);
        QNetworkReply* reply = post("https://id.twitch.tv/oauth2/device", {
            {"client_id", m_client_id},
            {"scopes", Twitch::TWITCH_LOGIN_SCOPES},
        });
        connect(reply, &QNetworkReply::finished, this, [this, reply]{
            reply->deleteLater();
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const QJsonObject answer = QJsonDocument::fromJson(reply->readAll()).object();
            m_device_code = answer.value("device_code").toString();
            if (status != 200 || m_device_code.isEmpty()){
                const QString why = answer.value("message").toString();
                stop(status == 0
                    ? tr_ui("Twitch could not be reached: %1").arg(reply->errorString())
                    : tr_ui("Twitch gave no code (%1). Is the Client ID right, and is the app of the type Public? Change the Client ID above, press Save, and log in again.")
                        .arg(why.isEmpty() ? "HTTP " + QString::number(status) : why)
                );
                return;
            }
            m_url = answer.value("verification_uri").toString();
            if (m_url.isEmpty()){
                m_url = "https://www.twitch.tv/activate";
            }
            m_interval_ms = std::max(2, answer.value("interval").toInt(5)) * 1000;
            m_deadline = QDateTime::currentMSecsSinceEpoch() + (int64_t)answer.value("expires_in").toInt(1800) * 1000;
            m_code->setText(tr_ui("Code: %1").arg(answer.value("user_code").toString()));
            say(tr_ui("twitch.tv/activate opens in your browser. Log in there with the account that answers in the chat, check the code above and press Authorize. AIPlaysAll waits for it."));
            QDesktopServices::openUrl(QUrl(m_url));
            m_poll.start(m_interval_ms);
        });
    }

    void poll(){
        if (m_device_code.isEmpty()){
            return;
        }
        if (QDateTime::currentMSecsSinceEpoch() > m_deadline){
            stop(tr_ui("The code expired: press Log in with Twitch again."));
            return;
        }
        QNetworkReply* reply = post("https://id.twitch.tv/oauth2/token", {
            {"client_id", m_client_id},
            {"scopes", Twitch::TWITCH_LOGIN_SCOPES},
            {"device_code", m_device_code},
            {"grant_type", "urn:ietf:params:oauth:grant-type:device_code"},
        });
        connect(reply, &QNetworkReply::finished, this, [this, reply]{
            reply->deleteLater();
            if (m_device_code.isEmpty()){
                return;     //  cancelled meanwhile
            }
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const QJsonObject answer = QJsonDocument::fromJson(reply->readAll()).object();
            const QString access = answer.value("access_token").toString();
            if (status == 200 && !access.isEmpty()){
                finish(answer);
                return;
            }
            const QString message = answer.value("message").toString().toLower();
            if (status == 0 || message.contains("pending")){
                m_poll.start(m_interval_ms);
                return;
            }
            if (message.contains("slow")){
                m_interval_ms += 5000;
                m_poll.start(m_interval_ms);
                return;
            }
            if (message.contains("denied")){
                stop(tr_ui("Twitch says the login was refused on twitch.tv/activate."));
                return;
            }
            stop(tr_ui("Twitch ended the login (%1): press Log in with Twitch again.").arg(answer.value("message").toString()));
        });
    }

    void finish(const QJsonObject& answer){
        m_device_code.clear();
        m_poll.stop();
        std::string error;
        if (!Twitch::save_twitch_login(
            answer.value("access_token").toString().toStdString(),
            answer.value("refresh_token").toString().toStdString(),
            (int64_t)answer.value("expires_in").toDouble(),
            m_client_id.toStdString(), error
        )){
            say(QString::fromStdString(error));
            return;
        }
        //  Whose token it is: that account answers in the chat.
        QNetworkRequest request{QUrl("https://id.twitch.tv/oauth2/validate")};
        request.setRawHeader("Authorization", "OAuth " + answer.value("access_token").toString().toUtf8());
        request.setTransferTimeout(10000);
        QNetworkReply* reply = m_network.get(request);
        say(tr_ui("Logged in. Testing..."));
        QPointer<QLabel> alive(m_state);
        connect(reply, &QNetworkReply::finished, this, [this, reply, alive]{
            reply->deleteLater();
            const QString login = QJsonDocument::fromJson(reply->readAll()).object().value("login").toString().toLower();
            if (!login.isEmpty()){
                Twitch::TwitchStreamOption& settings = Twitch::global_twitch_settings();
                const QString channel = QString::fromStdString((std::string)settings.CHANNEL).trimmed().toLower();
                settings.ACCOUNT.set(login == channel ? std::string() : login.toStdString());
                Twitch::save_global_twitch_settings();
            }
            const QString who = login.isEmpty() ? QString() : login;
            run_twitch_test([this, alive, who](bool ok){
                if (!alive){
                    return;
                }
                if (ok){
                    say(QString(QChar(0x2713)) + " " + (who.isEmpty()
                        ? tr_ui("Logged in with Twitch, and the test passed.")
                        : tr_ui("Logged in with Twitch as %1, and the test passed.").arg(who)));
                }else{
                    say(QString(QChar(0x2717)) + " " + tr_ui("Logged in, but the test failed: the tab Debug says why."));
                }
            });
        });
    }

    QNetworkAccessManager m_network;
    QTimer m_poll;
    QString m_client_id;
    QString m_device_code;
    QString m_url;
    int m_interval_ms = 5000;
    int64_t m_deadline = 0;

    QLabel* m_client_note;
    QLineEdit* m_client_field;
    QPushButton* m_client_save;
    std::vector<QWidget*> m_client_widgets;
    QPushButton* m_login;
    QPushButton* m_again;
    QPushButton* m_cancel;
    QLabel* m_code;
    QLabel* m_state;
};


//  The test button and the line for its outcome.
void test_row(StepCard& step, QWidget* parent, std::function<void(std::function<void(bool)>)> run, std::function<void(PanelTab)> show_tab){
    QPushButton* test = step_button(parent, "Test the connection", true);
    QPushButton* debug = step_button(parent, "Open the tab Debug");
    step.add(button_row({test, debug}));
    QPointer<QPushButton> test_ptr(test);
    QObject::connect(test, &QPushButton::clicked, test, [run, test_ptr](bool){
        test_ptr->setEnabled(false);
        test_ptr->setText(tr_ui("Testing..."));
        run([test_ptr](bool){
            if (test_ptr){
                test_ptr->setEnabled(true);
                test_ptr->setText(tr_ui("Test the connection"));
            }
        });
    });
    QObject::connect(debug, &QPushButton::clicked, debug, [show_tab](bool){
        show_tab(PanelTab::DEBUG);
    });
}

//  Draws the steps again twice a second.
void keep_fresh(QWidget* page, std::vector<StepCard> cards, std::function<std::vector<StepStatus>()> steps){
    const auto refresh = [cards, steps]{
        std::vector<StepStatus> now = steps();
        mark_next(now);
        for (size_t c = 0; c < cards.size() && c < now.size(); c++){
            StepCard card = cards[c];
            card.set(now[c]);
        }
    };
    refresh();
    QTimer* timer = new QTimer(page);
    timer->setInterval(500);
    QObject::connect(timer, &QTimer::timeout, page, refresh);
    timer->start();
    on_language_changed(page, refresh);
}

}


bool twitch_steps_done(){
    return !QString::fromStdString((std::string)Twitch::global_twitch_settings().CHANNEL).trimmed().isEmpty() &&
        last_twitch_test() != 0 &&
        (!Twitch::twitch_token().empty() || last_twitch_test() == 1);
}


QWidget* make_twitch_steps(QWidget* parent, std::function<void(PanelTab)> show_tab){
    QVBoxLayout* layout = nullptr;
    QWidget* root = steps_page(parent, layout,
        "Do these steps once, in this order. Each step turns green as soon as AIPlaysAll sees that it is done."
    );
    QWidget* page = static_cast<QScrollArea*>(root)->widget();
    std::vector<StepCard> cards;

    //  A token that was saved but not tested since the program started (or
    //  since it changed) is tested now, so that steps 2 and 3 say whether it works.
    if (!Twitch::twitch_token().empty() && last_twitch_test() == -1){
        run_twitch_test(nullptr);
    }

    cards.emplace_back(page, layout, 1, "Fill in your Twitch channel",
        "The name of your channel, as in twitch.tv/<i>name</i>. AIPlaysAll reads its chat while a program with a "
        "Twitch stream runs."
    );
    {
        QLineEdit* field = saving_field(cards.back(), page, "your channel name", false, [](const QString& value){
            Twitch::global_twitch_settings().CHANNEL.set(value.toLower().remove('#').toStdString());
            Twitch::save_global_twitch_settings();
        });
        field->setText(QString::fromStdString((std::string)Twitch::global_twitch_settings().CHANNEL));
    }

    cards.emplace_back(page, layout, 2, "Log in with Twitch",
        "To answer in the chat, AIPlaysAll needs a token of the account that answers (your channel, or a second "
        "account for a bot). Press <b>Log in with Twitch</b>: a code appears and twitch.tv/activate opens. Log in "
        "there with that account, check the code and press <b>Authorize</b>. AIPlaysAll gets the token itself, "
        "keeps it encrypted and renews it. Only if that does not work: paste a token by hand below (with "
        "<b>chat:read</b> and <b>chat:edit</b>; never the Client ID or the Client Secret)."
    );
    {
        new DeviceLogin(page, cards.back());
        QPushButton* help = step_button(page, "How to get a Twitch token");
        cards.back().add(button_row({help}));
        QObject::connect(help, &QPushButton::clicked, help, [](bool){
            QDesktopServices::openUrl(QUrl(Twitch::TWITCH_TOKEN_HELP_URL));
        });
        QVBoxLayout* box = new QVBoxLayout();
        box->setSpacing(6);
        add_twitch_token_box(page, box);
        cards.back().add(box);
    }

    cards.emplace_back(page, layout, 3, "Test the connection",
        "Twitch says whose the token is, what it may do and how long it is valid; then AIPlaysAll logs in to the "
        "chat and joins your channel, without saying anything in it."
    );
    test_row(cards.back(), page, run_twitch_test, show_tab);

    cards.emplace_back(page, layout, 4, "Save the stream key",
        "AIPlaysAll sends the picture to Twitch itself. The stream key is on Twitch: Creator Dashboard &gt; "
        "Settings &gt; Stream &gt; <b>Primary Stream key</b>. Save it in the tab Settings, under Stream."
    );
    {
        QPushButton* settings = step_button(page, "Open the tab Settings");
        cards.back().add(button_row({settings}));
        QObject::connect(settings, &QPushButton::clicked, settings, [show_tab](bool){
            show_tab(PanelTab::SETTINGS);
        });
    }

    cards.emplace_back(page, layout, 5, "Turn on \"Let the chat deviate\"",
        "In the tab Settings: with <b>Let the chat deviate</b> on, the chat votes on detours while a program with "
        "an auto play runs (the Auto Story of FireRed and LeafGreen). The rest of the stream is set there too."
    );
    {
        QPushButton* settings = step_button(page, "Open the tab Settings");
        cards.back().add(button_row({settings}));
        QObject::connect(settings, &QPushButton::clicked, settings, [show_tab](bool){
            show_tab(PanelTab::SETTINGS);
        });
    }
    layout->addStretch(1);

    keep_fresh(page, cards, twitch_steps);
    return root;
}


}
}
}
