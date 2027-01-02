/*  AIPlaysAll Stream Panel: the panel "Twitch" of the top bar
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <vector>
#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QScrollBar>
#include <QSslSocket>
#include <QStyle>
#include <QTabWidget>
#include <QTextEdit>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include "Common/Cpp/Color.h"
#include "Common/Qt/Options/ConfigWidget.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_CardFeed.h"
#include "AIPlaysAll_DirectStream.h"
#include "AIPlaysAll_Embed.h"
#include "AIPlaysAll_PoolThread.h"
#include "AIPlaysAll_TwitchStream.h"
#include "AIPlaysAll_Scrub.h"
#include "AIPlaysAll_StreamPanel.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace StreamPanel{



QString duration_text(int64_t ms){
    const int64_t seconds = std::max<int64_t>(0, ms / 1000);
    const int64_t h = seconds / 3600;
    const int64_t m = seconds / 60 % 60;
    const int64_t s = seconds % 60;
    if (h > 0){
        return QString("%1:%2:%3").arg(h).arg(m, 2, 10, QChar('0')).arg(s, 2, 10, QChar('0'));
    }
    return QString("%1:%2").arg(m).arg(s, 2, 10, QChar('0'));
}



//  ---------------------------------------------------------------------
//  Where the game, the overlay and the chat go on the stream
//  ---------------------------------------------------------------------

SceneLayout scene_layout(int width, int height, bool chat){
    width = std::max(width, 16);
    height = std::max(height, 16);
    SceneLayout layout;
    if (!chat){
        layout.game = QRect(0, 0, width, height);
        //  The overlay in the top right corner, over the game (it is
        //  transparent around its box).
        const double scale = std::min((double)width / 1920.0, (double)height / 1080.0);
        const int overlay_width = std::max(1, (int)std::lround(600 * scale));
        const int overlay_height = std::max(1, (int)std::lround(300 * scale));
        const int margin = (int)std::lround(24 * scale);
        layout.overlay = QRect(width - overlay_width - margin, margin, overlay_width, overlay_height);
        return layout;
    }
    //  The chat: about a fifth of the width, as a column on the right.
    const int chat_width = std::clamp(width * 22 / 100, std::min(320, width / 3), width / 3);
    layout.chat = QRect(width - chat_width, 0, chat_width, height);
    //  The game (16:9) at the top of the rest, the overlay in the strip under it.
    const int game_width = width - chat_width;
    const int game_height = std::min(height, game_width * 9 / 16);
    layout.game = QRect(0, 0, game_width, game_height);
    const double scale = std::min((double)game_width / 1920.0, (double)height / 1080.0);
    const int margin = std::max(1, (int)std::lround(16 * scale));
    const int strip = height - game_height - 2 * margin;
    if (strip >= (int)std::lround(120 * scale)){
        const int overlay_height = std::min(strip, (int)std::lround(300 * scale));
        const int overlay_width = std::min(game_width - 2 * margin, overlay_height * 2);
        layout.overlay = QRect(margin, game_height + margin, overlay_width, overlay_height);
    }else{
        const int overlay_width = std::max(1, (int)std::lround(600 * scale));
        const int overlay_height = std::max(1, (int)std::lround(300 * scale));
        layout.overlay = QRect(game_width - overlay_width - margin, margin, overlay_width, overlay_height);
    }
    return layout;
}

QString chat_url(const QString& channel){
    QString name = channel.trimmed().toLower();
    if (name.startsWith('#')){
        name = name.mid(1);
    }
    name = QString::fromLatin1(QUrl::toPercentEncoding(name));
    if (name.isEmpty()){
        return QString();
    }
    return "https://www.twitch.tv/popout/" + name + "/chat?popout=&darkpopout=";
}




//  ---------------------------------------------------------------------
//  The tests of the tabs Debug
//  ---------------------------------------------------------------------

namespace{

//  A test writes its steps to a debug log ("Test: ..."), and ends with done(ok).
class ConnectionTest : public QObject{
public:
    ConnectionTest(Twitch::DebugLog& log, std::function<void(bool ok)> done)
        : QObject(QCoreApplication::instance())
        , m_log(log)
        , m_done(std::move(done))
        , m_timer(this)
    {
        m_timer.setSingleShot(true);
        connect(&m_timer, &QTimer::timeout, this, [this]{
            fail(m_timeout_text);
        });
    }

protected:
    void ok(const QString& text){
        m_log.add(("Test: OK: " + text).toStdString(), false);
    }
    void info(const QString& text){
        m_log.add(("Test: " + text).toStdString(), false);
    }
    void warn(const QString& text){
        m_log.add(("Test: " + text).toStdString(), true);
    }
    void fail(const QString& text){
        if (m_finished){
            return;
        }
        m_log.add(("Test: FAILED: " + text).toStdString(), true);
        finish(false);
    }
    void finish(bool passed){
        if (m_finished){
            return;
        }
        m_finished = true;
        m_timer.stop();
        closing();
        m_log.add(passed ? "Test: done, all is well." : "Test: stopped at the line above.", !passed);
        if (m_done){
            m_done(passed);
        }
        deleteLater();
    }
    //  The step that comes now may take "ms"; "text" says what it means when not.
    void expect(int ms, const QString& text){
        m_timeout_text = text;
        m_timer.start(ms);
    }
    virtual void closing() = 0;

    bool m_finished = false;

private:
    Twitch::DebugLog& m_log;
    std::function<void(bool ok)> m_done;
    QTimer m_timer;
    QString m_timeout_text;
};


//  What the test found last.
int& twitch_result(){
    static int result = -1;
    return result;
}
//  What the test was done with (a hash of the token): an outcome only counts
//  while the same one is saved. (A test that passed as a guest says nothing
//  about a token saved after it.)
QByteArray& twitch_tested_with(){
    static QByteArray hash;
    return hash;
}
QByteArray secret_hash(const QString& secret){
    return QCryptographicHash::hash(secret.toUtf8(), QCryptographicHash::Sha256);
}
QByteArray current_twitch_hash(){
    return secret_hash(QString::fromStdString(Twitch::twitch_token_identity()));
}


//  Twitch: the token (Twitch says whose it is and what it may), the chat's
//  server, the login and the channel. Nothing is said in the chat.
class TwitchTest : public ConnectionTest{
public:
    explicit TwitchTest(std::function<void(bool ok)> done)
        : ConnectionTest(Twitch::twitch_debug(), std::move(done))
        , m_network(this)
        , m_socket(this)
    {
        const Twitch::TwitchStreamOption& settings = Twitch::global_twitch_settings();
        m_channel = lower(QString::fromStdString((std::string)settings.CHANNEL));
        const QString account = lower(QString::fromStdString((std::string)settings.ACCOUNT));
        m_account = account.isEmpty() ? m_channel : account;
        m_token = QString::fromStdString(Twitch::twitch_token()).trimmed();
        if (m_token.startsWith("oauth:")){
            m_token = m_token.mid(6);
        }
        connect(&m_socket, &QSslSocket::encrypted, this, [this]{ on_encrypted(); });
        connect(&m_socket, &QSslSocket::readyRead, this, [this]{ on_ready_read(); });
        connect(&m_socket, &QSslSocket::errorOccurred, this, [this](QAbstractSocket::SocketError error){
            if (m_finished){
                return;
            }
            switch (error){
            case QAbstractSocket::HostNotFoundError:
                fail(tr_ui("irc.chat.twitch.tv is not found. Is this computer online?"));
                return;
            case QAbstractSocket::SslHandshakeFailedError:
                fail(tr_ui("The secure connection to Twitch failed (%1). Is the date and time of this computer right? Does an antivirus or a proxy look into secure connections?").arg(m_socket.errorString()));
                return;
            case QAbstractSocket::RemoteHostClosedError:
                fail(m_logged_in ? tr_ui("Twitch closed the connection.") : tr_ui("Twitch closed the connection during the login: the token is probably wrong or expired."));
                return;
            default:
                fail(tr_ui("Twitch's chat could not be reached: %1").arg(m_socket.errorString()));
                return;
            }
        });
    }

    void start(){
        info(tr_ui("Testing the connection to Twitch's chat."));
        if (m_channel.isEmpty()){
            warn(tr_ui("No channel is set in the tab Settings: the test logs in, but joins no chat."));
        }else{
            info(tr_ui("Channel: #%1.").arg(m_channel));
        }
        if (m_token.isEmpty()){
            info(tr_ui("No token is saved: the chat is read as a guest, and nothing is answered."));
            connect_chat();
            return;
        }
        //  Twitch says whose the token is, what it may do and for how long.
        QNetworkRequest request(QUrl("https://id.twitch.tv/oauth2/validate"));
        request.setRawHeader("Authorization", "OAuth " + m_token.toUtf8());
        request.setTransferTimeout(10000);
        QNetworkReply* reply = m_network.get(request);
        expect(12000, tr_ui("id.twitch.tv does not answer. Is this computer online?"));
        connect(reply, &QNetworkReply::finished, this, [this, reply]{
            reply->deleteLater();
            if (m_finished){
                return;
            }
            on_validated(
                reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(),
                reply->readAll(), reply->errorString()
            );
        });
    }

private:
    static QString lower(const QString& text){
        QString out = text.trimmed().toLower();
        out.remove('#');
        out.remove(' ');
        return out;
    }

    virtual void closing() override{
        if (m_socket.state() == QAbstractSocket::ConnectedState){
            m_socket.write("QUIT\r\n");
            m_socket.flush();
        }
        m_socket.abort();
    }

    void on_validated(int status, const QByteArray& body, const QString& error){
        if (status == 401){
            fail(tr_ui("Twitch says the token is not valid (wrong, expired or taken back). Make a new one (How to get a Twitch token) and save it."));
            return;
        }
        if (status != 200){
            fail(tr_ui("id.twitch.tv could not be reached: %1").arg(status == 0 ? error : "HTTP " + QString::number(status)));
            return;
        }
        const QJsonObject answer = QJsonDocument::fromJson(body).object();
        const QString login = answer.value("login").toString().toLower();
        QStringList scopes;
        for (const QJsonValue& scope : answer.value("scopes").toArray()){
            scopes << scope.toString();
        }
        const int64_t seconds = (int64_t)answer.value("expires_in").toDouble();
        ok(tr_ui("the token is of the account %1 (scopes: %2).").arg(login, scopes.join(", ")));
        if (seconds > 0){
            info(tr_ui("The token is valid for %1 more hours.").arg(seconds / 3600));
        }
        if (!scopes.contains("chat:read") || !scopes.contains("chat:edit")){
            fail(tr_ui("The token lacks chat:read or chat:edit: make a new one with both scopes."));
            return;
        }
        if (!login.isEmpty() && login != m_account){
            fail(tr_ui("The token is of %1, but the account that answers is %2. Set \"The account that answers\" to %1, or save a token of %2.").arg(login, m_account));
            return;
        }
        connect_chat();
    }

    void connect_chat(){
        if (!QSslSocket::supportsSsl()){
            fail(tr_ui("This computer cannot make a secure connection (TLS): AIPlaysAll cannot reach Twitch's chat. Reinstall AIPlaysAll."));
            return;
        }
        expect(10000, tr_ui("irc.chat.twitch.tv does not answer within 10 seconds. Does a firewall block port 6697?"));
        m_socket.connectToHostEncrypted("irc.chat.twitch.tv", 6697);
    }

    void on_encrypted(){
        ok(tr_ui("Twitch's chat server answers (irc.chat.twitch.tv:6697, secure)."));
        m_socket.write("CAP REQ :twitch.tv/tags twitch.tv/commands\r\n");
        if (m_token.isEmpty()){
            m_socket.write("NICK justinfan" + QByteArray::number(10000 + QRandomGenerator::global()->bounded(80000)) + "\r\n");
        }else{
            m_socket.write("PASS oauth:" + m_token.toUtf8() + "\r\n");
            m_socket.write("NICK " + m_account.toUtf8() + "\r\n");
        }
        expect(10000, tr_ui("Twitch does not answer the login."));
    }

    void on_ready_read(){
        m_buffer += m_socket.readAll();
        while (!m_finished){
            const qsizetype end = m_buffer.indexOf('\n');
            if (end < 0){
                return;
            }
            const std::string line = m_buffer.left(end).toStdString();
            m_buffer.remove(0, end + 1);
            Twitch::IrcLine parsed;
            if (!Twitch::parse_irc_line(line, parsed)){
                continue;
            }
            on_line(parsed);
        }
    }

    void on_line(const Twitch::IrcLine& line){
        const QString last = line.params.empty() ? QString() : QString::fromStdString(line.params.back());
        if (line.command == "PING"){
            m_socket.write("PONG :" + last.toUtf8() + "\r\n");
            return;
        }
        if (line.command == "NOTICE"){
            QString why = tr_ui("Twitch says: %1").arg(last);
            if (!m_logged_in && last.contains("authentication failed", Qt::CaseInsensitive)){
                why += " " + tr_ui("The token is wrong or expired, or not of the account %1.").arg(m_account);
            }else if (!m_logged_in && last.contains("improperly formatted", Qt::CaseInsensitive)){
                why += " " + tr_ui("The token is not a user access token (oauth:...).");
            }
            fail(why);
            return;
        }
        if (line.command == "001"){
            m_logged_in = true;
            ok(m_token.isEmpty() ? tr_ui("logged in to the chat as a guest.") : tr_ui("logged in to the chat as %1.").arg(m_account));
            if (m_channel.isEmpty()){
                finish(true);
                return;
            }
            m_socket.write("JOIN #" + m_channel.toUtf8() + "\r\n");
            expect(8000, tr_ui("Twitch does not confirm the chat of #%1. Is the name of the channel right?").arg(m_channel));
            return;
        }
        if (line.command == "USERSTATE"){
            //  What the account may do in this chat (comes with the JOIN).
            const auto tag = [&](const char* name){
                const auto iter = line.tags.find(name);
                return iter == line.tags.end() ? std::string() : iter->second;
            };
            const std::string badges = tag("badges");
            m_rights_known = true;
            m_moderator = tag("mod") == "1" ||
                badges.find("broadcaster/") != std::string::npos ||
                badges.find("moderator/") != std::string::npos ||
                m_account == m_channel;
            if (m_joined){
                report_rights();
                finish(true);
            }
            return;
        }
        if (line.command == "ROOMSTATE" && !m_joined){
            m_joined = true;
            ok(tr_ui("joined the chat of #%1. (Nothing was said in it.)").arg(m_channel));
            report_room(line);
            if (m_token.isEmpty() || m_rights_known){
                report_rights();
                finish(true);
                return;
            }
            //  (USERSTATE may come just after.)
            QTimer::singleShot(2000, this, [this]{
                if (!m_finished){
                    report_rights();
                    finish(true);
                }
            });
            return;
        }
    }

    //  The modes of the chat that stop viewers or the answers.
    void report_room(const Twitch::IrcLine& line){
        const auto number = [&](const char* name) -> int{
            const auto iter = line.tags.find(name);
            return iter == line.tags.end() || iter->second.empty() ? -1 : std::atoi(iter->second.c_str());
        };
        const int followers_only = number("followers-only");
        if (followers_only >= 0){
            warn(tr_ui("The chat is in followers-only mode (%1 minutes): a viewer who just followed cannot vote at first.").arg(followers_only));
        }
        if (number("emote-only") == 1){
            warn(tr_ui("The chat is in emote-only mode: nobody can vote with !1 or propose with !detour. Turn it off."));
        }
        if (number("subs-only") == 1){
            warn(tr_ui("The chat is in subscribers-only mode: only subscribers can vote."));
        }
        if (number("slow") > 0){
            info(tr_ui("Slow mode is on: %1 seconds between two lines of a viewer.").arg(number("slow")));
        }
    }
    void report_rights(){
        if (m_token.isEmpty()){
            return;
        }
        if (m_account == m_channel || m_moderator){
            ok(tr_ui("the account %1 is the streamer or a moderator in this chat: its answers get through, also in followers-only mode.").arg(m_account));
        }else if (m_rights_known){
            warn(tr_ui("The account %1 is no moderator in #%2: in followers-only or slow mode Twitch may drop its answers. Type /mod %1 in your chat.").arg(m_account, m_channel));
        }
    }

private:
    QNetworkAccessManager m_network;
    QSslSocket m_socket;
    QString m_channel;
    QString m_account;
    QString m_token;
    QByteArray m_buffer;
    bool m_logged_in = false;
    bool m_joined = false;
    bool m_rights_known = false;
    bool m_moderator = false;
};

}



//  ---------------------------------------------------------------------
//  The panels
//  ---------------------------------------------------------------------

namespace{

QLabel* label(QWidget* parent, const char* object_name, const QString& text, bool rich = false){
    QLabel* out = new QLabel(text, parent);
    out->setObjectName(object_name);
    out->setWordWrap(true);
    out->setTextFormat(rich ? Qt::RichText : Qt::PlainText);
    return out;
}

QPushButton* button(QWidget* parent, const char* object_name, const QString& text){
    QPushButton* out = new QPushButton(text, parent);
    out->setObjectName(object_name);
    out->setCursor(Qt::PointingHandCursor);
    return out;
}

//  A page that scrolls, with a column of its own.
QWidget* scrolling_page(QWidget* parent, QVBoxLayout*& layout){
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
    return scroll;
}

void section(QWidget* page, QVBoxLayout* layout, const char* text){
    layout->addSpacing(6);
    layout->addWidget(label(page, "ppCardTitle", text));
}

//  A saved secret (a password or a token), so that one can see that it is
//  there: once saved, the field shows dots and "Saved", with Change, Test and
//  Forget. Change empties the field to type a new one (Show shows what is
//  typed); Save saves it, shows "Saved" again and tests it at once, and the
//  outcome of the test stays under the field.
struct SecretBox{
    const char* placeholder = "";
    std::function<bool()> saved;
    //  Saves "value" (not empty). Returns an error (English), empty when saved.
    std::function<QString(const QString& value)> save;
    std::function<void()> forget;
    //  The test of the tab Debug, and where it writes its steps (for the
    //  reason when it fails).
    std::function<void(std::function<void(bool ok)>)> test;
    Twitch::DebugLog* log = nullptr;
    //  The texts of the box (English): when saved, when not, and when the
    //  test passed.
    const char* saved_text = "";
    const char* none_text = "";
    const char* passed_text = "";
    //  Optional: what the live connection says about the saved secret now
    //  (empty: nothing). "problem" makes it red.
    std::function<QString(bool& problem)> live;
    //  Optional: a button that gets the secret by itself. "fetch" returns it, or empty when it
    //  cannot; "can_fetch" says whether to show the button now.
    const char* fetch_text = "";
    std::function<bool()> can_fetch;
    std::function<QString()> fetch;
    //  Optional: checks what was typed before it is saved, and Test checks
    //  what is typed (not the saved one) while the field is open. "done"
    //  gets an error (English, shown red: then it is not saved), or the
    //  line to show when it is right ("ok" true).
    std::function<void(const QString& value, QObject* owner, std::function<void(bool ok, const QString& text)> done)> check;
};

//  The line that says why a test failed: the last "FAILED" line of its log.
QString failed_reason(Twitch::DebugLog* log){
    if (log == nullptr){
        return QString();
    }
    const std::string head = "Test: FAILED: ";
    const std::vector<Twitch::DebugLine> lines = log->lines();
    for (auto it = lines.rbegin(); it != lines.rend(); ++it){
        if (it->text.rfind(head, 0) == 0){
            return QString::fromStdString(it->text.substr(head.size()));
        }
    }
    return QString();
}

void secret_box(QWidget* page, QVBoxLayout* layout, SecretBox box){
    //  The dots shown for a saved secret (never the secret itself).
    const QString DOTS(12, QChar('x'));

    QLineEdit* field = new QLineEdit(page);
    field->setObjectName("ppAssistantField");
    field->setEchoMode(QLineEdit::Password);
    QPushButton* show = button(page, "ppSecondary", "Show");
    show->setCheckable(true);
    QHBoxLayout* field_row = new QHBoxLayout();
    field_row->setSpacing(8);
    field_row->addWidget(field, 1);
    field_row->addWidget(show);
    layout->addLayout(field_row);

    QLabel* state = label(page, "ppAssistantSmall", QString());
    QLabel* result = label(page, "ppAssistantSmall", QString());
    QLabel* result_problem = label(page, "ppAssistantProblem", QString());
    layout->addWidget(state);
    layout->addWidget(result);
    layout->addWidget(result_problem);
    result->setVisible(false);
    result_problem->setVisible(false);

    QPushButton* save_button = button(page, "ppPrimary", "Save");
    QPushButton* cancel_button = button(page, "ppSecondary", "Cancel");
    QPushButton* change_button = button(page, "ppSecondary", "Change");
    QPushButton* test_button = button(page, "ppSecondary", "Test");
    QPushButton* forget_button = button(page, "ppSecondary", "Forget");
    QPushButton* fetch_button = button(page, "ppPrimary", box.fetch_text);
    fetch_button->setVisible(false);
    QHBoxLayout* row = new QHBoxLayout();
    row->setSpacing(8);
    row->addWidget(fetch_button);
    row->addWidget(save_button);
    row->addWidget(cancel_button);
    row->addWidget(change_button);
    row->addWidget(test_button);
    row->addWidget(forget_button);
    row->addStretch(1);
    layout->addLayout(row);

    //  Typing a new one (or none is saved): the field is open.
    std::shared_ptr<bool> editing = std::make_shared<bool>(false);
    //  What was shown last, so that the timer only draws a change.
    std::shared_ptr<int> shown = std::make_shared<int>(-1);
    std::shared_ptr<bool> testing = std::make_shared<bool>(false);

    const auto draw = [=]{
        const bool is_saved = box.saved();
        const bool open = *editing || !is_saved;
        const int now = (open ? 1 : 0) + (is_saved ? 2 : 0) + (*editing ? 4 : 0);
        if (*shown != now){
            *shown = now;
            field->setReadOnly(!open);
            if (open){
                if (field->text() == DOTS){
                    field->clear();
                }
                field->setPlaceholderText(tr_ui(box.placeholder));
            }else{
                field->setText(DOTS);
                field->setEchoMode(QLineEdit::Password);
                show->setChecked(false);
            }
            show->setVisible(open);
            save_button->setVisible(open);
            cancel_button->setVisible(*editing && is_saved);
            change_button->setVisible(!open);
            forget_button->setVisible(!open);
        }
        test_button->setVisible(!open || !is_saved || (box.check && *editing));
        fetch_button->setVisible(box.fetch && box.can_fetch && box.can_fetch());
        test_button->setEnabled(!*testing);
        test_button->setText(*testing ? tr_ui("Testing...") : tr_ui("Test"));

        QString text = is_saved
            ? QString(QChar(0x2713)) + " " + tr_ui(box.saved_text)
            : tr_ui(box.none_text);
        bool problem = false;
        if (box.live && is_saved && !*testing){
            const QString live = box.live(problem);
            if (!live.isEmpty()){
                text += "\n" + live;
            }
        }
        if (state->text() != text){
            state->setText(text);
        }
        const QString style = problem ? "ppAssistantProblem" : "ppAssistantSmall";
        if (state->objectName() != style){
            state->setObjectName(style);
            state->style()->unpolish(state);
            state->style()->polish(state);
        }
    };

    const auto show_result = [=](bool ok, const QString& text){
        result->setText(text);
        result_problem->setText(text);
        result->setVisible(ok && !text.isEmpty());
        result_problem->setVisible(!ok && !text.isEmpty());
    };

    const auto run_test = [=]{
        if (!box.test || *testing){
            return;
        }
        *testing = true;
        show_result(true, tr_ui("Testing..."));
        draw();
        QPointer<QLabel> alive(state);
        Twitch::DebugLog* log = box.log;
        const char* passed_text = box.passed_text;
        const std::function<bool()> saved_now = box.saved;
        box.test([=](bool ok){
            *testing = false;
            if (!alive){
                return;
            }
            if (ok){
                const QString passed = saved_now() ? tr_ui(passed_text) : tr_ui("Tested: the connection works.");
                show_result(true, QString(QChar(0x2713)) + " " + passed);
            }else{
                QString reason = failed_reason(log);
                if (reason.isEmpty()){
                    reason = tr_ui("the tab Debug shows at which step.");
                }
                show_result(false, QString(QChar(0x2717)) + " " + tr_ui("The test failed: %1").arg(reason));
            }
            draw();
        });
    };

    const auto store_now = [=](const QString& value){
        const QString error = box.save(value);
        if (!error.isEmpty()){
            show_result(false, error);
            return;
        }
        field->clear();
        *editing = false;
        show_result(true, QString());
        draw();
        run_test();
    };
    //  What is typed and not saved yet (the field is open).
    const auto typed = [=]{
        const QString value = field->text().trimmed();
        return value.isEmpty() || value == DOTS || field->isReadOnly() ? QString() : value;
    };
    //  Checks what is typed (box.check); "then" runs when it is right.
    const auto check_typed = [=](const QString& value, std::function<void()> then){
        if (*testing){
            return;
        }
        *testing = true;
        show_result(true, tr_ui("Checking..."));
        draw();
        QPointer<QLineEdit> alive(field);
        box.check(value, field, [=](bool ok, const QString& text){
            *testing = false;
            if (!alive){
                return;
            }
            show_result(ok, text);
            draw();
            if (ok && then){
                then();
            }
        });
    };
    const auto save_now = [=]{
        const QString value = typed();
        if (value.isEmpty()){
            return;
        }
        if (box.check){
            check_typed(value, [=]{ store_now(value); });
            return;
        }
        store_now(value);
    };

    QObject::connect(save_button, &QPushButton::clicked, field, [save_now](bool){ save_now(); });
    QObject::connect(field, &QLineEdit::returnPressed, field, save_now);
    QObject::connect(show, &QPushButton::toggled, field, [field](bool on){
        field->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
    });
    QObject::connect(change_button, &QPushButton::clicked, field, [=](bool){
        *editing = true;
        field->clear();
        show_result(true, QString());
        draw();
        field->setFocus();
    });
    QObject::connect(cancel_button, &QPushButton::clicked, field, [=](bool){
        *editing = false;
        field->clear();
        draw();
    });
    QObject::connect(test_button, &QPushButton::clicked, field, [=](bool){
        //  Something typed and not saved: Test checks that, not the saved one
        //  (MajorLOL, 11 December 2026: "Test" passed on what was saved, and
        //  what they had typed was the Client ID).
        const QString value = typed();
        if (box.check && !value.isEmpty()){
            check_typed(value, nullptr);
            return;
        }
        run_test();
    });
    QObject::connect(fetch_button, &QPushButton::clicked, field, [=](bool){
        if (!box.fetch){
            return;
        }
        const QString value = box.fetch();
        if (value.isEmpty()){
            show_result(false, QString(QChar(0x2717)) + " " + tr_ui("It could not be found: type it in by hand."));
            return;
        }
        const QString error = box.save(value);
        if (!error.isEmpty()){
            show_result(false, error);
            return;
        }
        field->clear();
        *editing = false;
        show_result(true, QString());
        draw();
        run_test();
    });
    QObject::connect(forget_button, &QPushButton::clicked, field, [=](bool){
        box.forget();
        *editing = false;
        field->clear();
        show_result(true, QString());
        draw();
    });

    draw();
    //  Saved in the other tab, or the connection changed: drawn again.
    QTimer* timer = new QTimer(field);
    timer->setInterval(1000);
    QObject::connect(timer, &QTimer::timeout, field, draw);
    timer->start();
    on_language_changed(field, [shown, draw]{
        *shown = -1;
        draw();
    });
}

}


namespace{

//  The chat test: the chat of the channel is read for 10 minutes as in a
//  program with a Twitch stream (!help, !detour, the votes, the overlay,
//  the coins), but without a game: a winner "plays" for at most a minute,
//  in which nothing is pressed. To try the chat on a real stream without a
//  console. One at a time; it lives on when the panel is put away.
class ChatTest{
public:
    static ChatTest& instance(){
        static ChatTest test;
        return test;
    }
    ~ChatTest(){
        //  At the program's end: left to the end of the process, after Qt.
        (void)m_timer.release();
        (void)m_stream.release();
    }
    bool running() const{ return m_stream != nullptr; }
    int64_t seconds_left() const{
        return running() ? std::max<int64_t>(0, (m_ends - QDateTime::currentMSecsSinceEpoch()) / 1000) : 0;
    }

    void start(){
        if (running()){
            return;
        }
        Twitch::save_global_twitch_settings();
        Twitch::twitch_debug().add(
            "Chat test started for 10 minutes: the chat is read as in a program with a Twitch stream, "
            "but no game is played. Type !help, propose with !detour <idea> and vote with !1, !2 ..."
        );
        m_stream = std::make_unique<Twitch::Stream>(
            global_logger_tagged(), Twitch::global_twitch_settings(), "Chat test (no game)"
        );
        m_ends = QDateTime::currentMSecsSinceEpoch() + 10 * 60 * 1000;
        m_playing = false;
        m_timer = std::make_unique<QTimer>();
        m_timer->setInterval(500);
        QObject::connect(m_timer.get(), &QTimer::timeout, [this]{ tick(); });
        m_timer->start();
    }

    void stop(const char* why){
        if (!running()){
            return;
        }
        m_timer.reset();
        Twitch::twitch_debug().add(std::string("Chat test ended: ") + why);
        //  (Ending the connection may wait for Twitch a moment: not on the
        //  thread of the window.)
        PoolThread([stream = std::shared_ptr<Twitch::Stream>(std::move(m_stream))]() mutable {
            stream.reset();
        }).detach();
    }

private:
    void tick(){
        const int64_t now = QDateTime::currentMSecsSinceEpoch();
        Twitch::Stream& stream = *m_stream;
        if (m_playing){
            if (stream.stop_asked() || now >= m_play_ends){
                stream.returning(stream.stop_asked()
                    ? "A moderator ended the detour (chat test)."
                    : "The detour is over (chat test: no game was played)."
                );
                stream.deviation_ended();
                m_playing = false;
                Twitch::twitch_debug().add("Chat test: the detour ended; the chat may propose again after the cooldown.");
            }
        }else if (const std::optional<Twitch::Choice> winner = stream.waiting()){
            const int64_t limit = std::min<int64_t>(stream.next_limit(), 60 * 1000);
            stream.deviation_begins(limit);
            stream.thought("This is a chat test: no game is played, the detour only runs its clock.");
            m_playing = true;
            m_play_ends = now + limit;
            Twitch::twitch_debug().add(
                "Chat test: the chat chose \"" + winner->idea + "\" (by " + winner->by + ", " +
                std::to_string(winner->votes) + " votes). In a real run the AI plays it now; the test only "
                "runs the clock for " + std::to_string(limit / 1000) + " s."
            );
        }
        if (now >= m_ends){
            if (m_playing){
                stream.returning("The chat test is over.");
                stream.deviation_ended();
                m_playing = false;
            }
            stop("the 10 minutes are over.");
        }
    }

private:
    std::unique_ptr<Twitch::Stream> m_stream;
    std::unique_ptr<QTimer> m_timer;
    int64_t m_ends = 0;
    bool m_playing = false;
    int64_t m_play_ends = 0;
};

//  The tab "Debug": what happened with the connection ("log"), a button that
//  tests it ("test" starts one and calls back when it ends), Copy and Clear.
//  "status" gives a line on how the connection goes now.
QWidget* debug_page(
    QWidget* parent, Twitch::DebugLog& log, const char* intro,
    std::function<QString()> status,
    std::function<void(std::function<void(bool ok)> done)> test,
    std::function<void(QWidget* page, QVBoxLayout* layout)> extra = nullptr
){
    QVBoxLayout* layout = nullptr;
    QWidget* root = scrolling_page(parent, layout);
    QWidget* page = static_cast<QScrollArea*>(root)->widget();

    QLabel* now = label(page, "ppAssistantTitle", QString());
    layout->addWidget(now);
    layout->addWidget(label(page, "ppCardText", intro));

    QHBoxLayout* row = new QHBoxLayout();
    row->setSpacing(8);
    QPushButton* run = button(page, "ppPrimary", "Test the connection");
    QPushButton* copy = button(page, "ppSecondary", "Copy");
    QPushButton* clear = button(page, "ppSecondary", "Clear");
    row->addWidget(run);
    row->addWidget(copy);
    row->addWidget(clear);
    row->addStretch(1);
    layout->addLayout(row);
    QLabel* verdict = label(page, "ppAssistantSmall", QString());
    verdict->setVisible(false);
    layout->addWidget(verdict);
    if (extra){
        extra(page, layout);
    }

    QTextEdit* view = new QTextEdit(page);
    view->setObjectName("ppDebugLog");
    view->setReadOnly(true);
    view->setLineWrapMode(QTextEdit::WidgetWidth);
    view->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    view->setMinimumHeight(320);
    layout->addWidget(view, 1);

    QPointer<QPushButton> run_ptr(run);
    QPointer<QLabel> verdict_ptr(verdict);
    QObject::connect(run, &QPushButton::clicked, page, [test, run_ptr, verdict_ptr](bool){
        if (run_ptr){
            run_ptr->setEnabled(false);
        }
        if (verdict_ptr){
            verdict_ptr->setText(tr_ui("Testing..."));
            verdict_ptr->setVisible(true);
        }
        //  (The panel may be put away before the test ends.)
        test([run_ptr, verdict_ptr](bool passed){
            if (run_ptr){
                run_ptr->setEnabled(true);
            }
            if (verdict_ptr){
                verdict_ptr->setText(passed
                    ? tr_ui("The test passed: the connection works.")
                    : tr_ui("The test failed: the red line in the list below says why and what to do."));
            }
        });
    });
    //  (The logs live as long as the program.)
    Twitch::DebugLog* const log_ptr = &log;
    QObject::connect(copy, &QPushButton::clicked, page, [log_ptr](bool){
        QApplication::clipboard()->setText(scrub_private_text(QString::fromStdString(log_ptr->text())));
    });
    QObject::connect(clear, &QPushButton::clicked, page, [log_ptr](bool){
        log_ptr->clear();
    });

    //  Drawn again when the log changes.
    std::shared_ptr<uint64_t> shown = std::make_shared<uint64_t>(UINT64_MAX);
    const auto refresh = [log_ptr, now, view, status, shown]{
        now->setText(status());
        const uint64_t version = log_ptr->version();
        if (version == *shown){
            return;
        }
        *shown = version;
        QScrollBar* bar = view->verticalScrollBar();
        const bool at_end = bar->value() >= bar->maximum() - 4;
        QString html;
        const std::vector<Twitch::DebugLine> lines = log_ptr->lines();
        if (lines.empty()){
            html = "<i>" + tr_ui("Nothing yet.").toHtmlEscaped() + "</i>";
        }
        for (const Twitch::DebugLine& line : lines){
            QString text = QDateTime::fromMSecsSinceEpoch(line.time_ms).toString("HH:mm:ss") + "  " +
                QString::fromStdString(line.text);
            if (line.repeats > 1){
                text += " (x" + QString::number(line.repeats) + ")";
            }
            html += line.problem
                ? "<div style=\"color:#ff6b6b\">" + text.toHtmlEscaped() + "</div>"
                : "<div>" + text.toHtmlEscaped() + "</div>";
        }
        view->setHtml(html);
        if (at_end){
            bar->setValue(bar->maximum());
        }
    };
    refresh();
    QTimer* timer = new QTimer(page);
    timer->setInterval(500);
    QObject::connect(timer, &QTimer::timeout, page, refresh);
    timer->start();
    on_language_changed(page, [refresh, shown]{
        *shown = UINT64_MAX;
        refresh();
    });
    return root;
}

//  The tabs "Steps", "Settings" and "Debug" (PanelTab). It opens on Steps
//  until those are all done.
QWidget* with_tabs(
    QWidget* parent, QWidget* settings, QWidget* debug, bool done,
    std::function<QWidget*(QWidget*, std::function<void(PanelTab)>)> make_steps
){
    QTabWidget* tabs = new QTabWidget(parent);
    tabs->setObjectName("ppStreamTabs");
    tabs->setDocumentMode(true);
    QPointer<QTabWidget> tabs_ptr(tabs);
    QWidget* steps = make_steps(parent, [tabs_ptr](PanelTab tab){
        if (tabs_ptr){
            tabs_ptr->setCurrentIndex((int)tab);
        }
    });
    tabs->addTab(steps, "Steps");
    tabs->addTab(settings, "Settings");
    tabs->addTab(debug, "Debug");
    tabs->setCurrentIndex((int)(done ? PanelTab::SETTINGS : PanelTab::STEPS));
    return tabs;
}

}


namespace{

//  The chat between runs (13 December 2026, MajorLOL: "!help and !detour do
//  nothing in the chat"; their AutoStory had stopped, the stream was still
//  live, and a program's Stream reads the chat only while it runs). While
//  the stream is live and no program reads the chat
//  (Twitch::program_reads_chat(), in any installation), a Stream "between
//  runs" answers !help and tells the chat why the detours wait: none runs,
//  one starts, or "Let the chat deviate" is off (MajorLOL, 15 December
//  2026: !help got no answer while AutoStory ran with the Twitch logo off).
//  Only in the main window's own process (not in an installation inside
//  it), checked every 3 seconds.
class BetweenRunsChat{
public:
    static BetweenRunsChat& instance(){
        static BetweenRunsChat chat;
        return chat;
    }
    ~BetweenRunsChat(){
        //  At the program's end: left to the end of the process, after Qt.
        (void)m_timer.release();
        (void)m_stream.release();
    }

    void start(QObject* parent){
        if (m_timer){
            return;
        }
        m_timer = std::make_unique<QTimer>();
        m_timer->setInterval(3000);
        QObject::connect(m_timer.get(), &QTimer::timeout, parent, [this]{ tick(); });
        m_timer->start();
    }

private:
    static bool live(){
        const DirectStream::State state = DirectStream::status().state;
        return state == DirectStream::State::LIVE || state == DirectStream::State::RECONNECTING;
    }

    void tick(){
        Twitch::TwitchStreamOption& settings = Twitch::global_twitch_settings();
        const bool is_live = live();
        std::string why_not;
        if (!is_live){
            why_not = "the stream is not live";
        }else if (Twitch::program_reads_chat()){
            why_not = "a program reads the chat";
        }else if (((std::string)settings.CHANNEL).empty()){
            why_not = "no channel is set";
        }else if (!settings.ANSWER || Twitch::twitch_token().empty()){
            why_not = "the program may not answer in the chat (no token, or \"Answer in the chat\" is off)";
        }
        if (why_not.empty()){
            m_said = false;
            if (!m_stream){
                m_stream = std::make_unique<Twitch::Stream>(
                    global_logger_tagged(), settings, "No program runs", true
                );
            }
            return;
        }
        if (m_stream){
            //  (Ending the connection may wait for Twitch a moment: not on
            //  the thread of the window.)
            PoolThread([stream = std::shared_ptr<Twitch::Stream>(std::move(m_stream))]() mutable {
                stream.reset();
            }).detach();
        }
        //  Live, nothing reads the chat, and it may not be answered: say so
        //  once, as commands in the chat get no answer now.
        if (is_live && why_not != "a program reads the chat"){
            if (!m_said){
                m_said = true;
                Twitch::twitch_debug().add(
                    "The stream is live and nothing reads the chat, so commands in it (!help, !detour) get no answer: " +
                    why_not + ".", true
                );
            }
        }else{
            m_said = false;
        }
    }

    std::unique_ptr<Twitch::Stream> m_stream;
    std::unique_ptr<QTimer> m_timer;
    bool m_said = false;
};

}


void start_between_runs_chat(QObject* parent){
    if (is_embedded()){
        return;
    }
    BetweenRunsChat::instance().start(parent);
}

void run_twitch_test(std::function<void(bool ok)> done){
    Twitch::save_global_twitch_settings();
    {
        //  A token of "Log in with Twitch" that (nearly) expired is renewed first.
        std::string error;
        if (!Twitch::refresh_twitch_token(false, error)){
            Twitch::twitch_debug().add("Test: " + error, true);
        }
    }
    const QByteArray tested = current_twitch_hash();
    (new TwitchTest([done, tested](bool passed){
        twitch_result() = passed ? 1 : 0;
        twitch_tested_with() = tested;
        if (done){
            done(passed);
        }
    }))->start();
}
int last_twitch_test(){
    return twitch_tested_with() == current_twitch_hash() ? twitch_result() : -1;
}



//  A token that was typed, before it is saved: Twitch says whether it is a
//  token at all (id.twitch.tv/oauth2/validate). The Client ID and the Client
//  Secret look like a token (30 letters and digits) but are not one.
void check_twitch_token(const QString& typed, QObject* owner, std::function<void(bool ok, const QString& text)> done){
    QString token = typed.trimmed();
    token.remove(' ');
    if (token.startsWith("oauth:", Qt::CaseInsensitive)){
        token = token.mid(6);
    }
    const QString client_id = QString::fromStdString(Twitch::twitch_client_id()).trimmed().toLower();
    if (!client_id.isEmpty() && token.toLower() == client_id){
        done(false, QString(QChar(0x2717)) + " " + tr_ui(
            "This is the Client ID of your Twitch app, not a token: it is not saved here. The Client ID belongs in "
            "the field \"Client ID of your Twitch app\" above. Then press Log in with Twitch: AIPlaysAll gets the "
            "token itself, and nothing needs to be pasted here."
        ));
        return;
    }
    QNetworkAccessManager* network = new QNetworkAccessManager(owner);
    QNetworkRequest request(QUrl("https://id.twitch.tv/oauth2/validate"));
    request.setRawHeader("Authorization", "OAuth " + token.toUtf8());
    request.setTransferTimeout(10000);
    QNetworkReply* reply = network->get(request);
    QObject::connect(reply, &QNetworkReply::finished, network, [network, reply, done]{
        reply->deleteLater();
        network->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QJsonObject answer = QJsonDocument::fromJson(reply->readAll()).object();
        if (status == 200){
            const QString login = answer.value("login").toString();
            bool can_read = false;
            for (const QJsonValue& scope : answer.value("scopes").toArray()){
                can_read = can_read || scope.toString() == "chat:read";
            }
            if (!can_read){
                done(false, QString(QChar(0x2717)) + " " + tr_ui(
                    "Twitch knows this token, but it may not read the chat (no chat:read): it is not saved. "
                    "Press Log in with Twitch instead."
                ));
                return;
            }
            done(true, QString(QChar(0x2713)) + " " + (login.isEmpty()
                ? tr_ui("Twitch accepts this token.")
                : tr_ui("Twitch accepts this token, of the account %1.").arg(login)));
            return;
        }
        if (status == 401 || status == 400){
            done(false, QString(QChar(0x2717)) + " " + tr_ui(
                "Twitch does not accept this as a token, so it is not saved. Is it the Client ID or the Client "
                "Secret of your app? Those are no token. Press Log in with Twitch instead: AIPlaysAll gets the "
                "token itself."
            ));
            return;
        }
        //  Twitch could not be asked: it is saved, and the test after saving
        //  says more.
        done(true, QString());
    });
}

void add_twitch_token_box(QWidget* parent, QVBoxLayout* layout){
    SecretBox box;
    box.placeholder = "A Twitch token (oauth:...)";
    box.saved = []{ return !Twitch::twitch_token().empty(); };
    box.save = [](const QString& value){
        std::string error;
        Twitch::set_twitch_token(value.toStdString(), error);
        return QString::fromStdString(error);
    };
    box.forget = []{
        std::string error;
        Twitch::set_twitch_token(std::string(), error);
    };
    box.test = run_twitch_test;
    box.log = &Twitch::twitch_debug();
    box.saved_text = "A token is saved, encrypted for your Windows account.";
    box.none_text = "No token is saved: the chat is only read.";
    box.passed_text = "Tested: Twitch's chat works with this token.";
    box.check = check_twitch_token;
    box.live = [](bool& problem){
        switch (last_twitch_test()){
        case 1:
            return tr_ui("Tested: Twitch's chat works with this token.");
        case 0:
            problem = true;
            return tr_ui("The test failed with this token: Twitch does not accept it. Make sure you pasted the token itself (not the Client ID or the Client Secret), and press Change.");
        default:
            return tr_ui("Not tested yet: press Test.");
        }
    };
    secret_box(parent, layout, std::move(box));
}




//  The stream: the key, its settings, and Start / Stop with how it goes
//  (AIPlaysAll_DirectStream.h).
void add_direct_stream_section(QWidget* page, QVBoxLayout* layout){
    section(page, layout, "Stream (experimental)");
    layout->addWidget(label(page, "ppCardText",
        "AIPlaysAll sends the game and its sound to Twitch itself, with the overlay of the chat's game and the "
        "chat as a column next to it. No other program is needed. The game is the capture card, or the phone. "
        "The stream key is on Twitch: Creator Dashboard > Settings > Stream > Primary Stream key. The button "
        "Start stream of the side bar starts and stops it."
    ));

    SecretBox box;
    box.placeholder = "The stream key of Twitch (live_...)";
    box.saved = []{ return !DirectStream::stream_key().isEmpty(); };
    box.save = [](const QString& value){
        QString error;
        DirectStream::set_stream_key(value, error);
        return error;
    };
    box.forget = []{
        QString error;
        DirectStream::set_stream_key(QString(), error);
    };
    box.test = DirectStream::test_connection;
    box.log = &DirectStream::direct_debug();
    box.saved_text = "A stream key is saved, encrypted for your Windows account.";
    box.none_text = "No stream key is saved.";
    box.passed_text = "Tested: Twitch's server takes the key.";
    secret_box(page, layout, std::move(box));

    ConfigWidget* options = ConfigWidget::make_from_option(DirectStream::direct_settings(), page);
    layout->addWidget(&options->widget());

    //  The key of the second destination: there while one is chosen (the last
    //  option above).
    QWidget* second = new QWidget(page);
    QVBoxLayout* second_layout = new QVBoxLayout(second);
    second_layout->setContentsMargins(0, 0, 0, 0);
    second_layout->setSpacing(layout->spacing());
    second_layout->addWidget(label(second, "ppCardText",
        "The key of that site. YouTube: YouTube Studio > Create > Go live > Stream > Stream key (the first time, "
        "YouTube takes up to 24 hours to turn on live streaming). Kick: Creator Dashboard > Settings > Stream key, "
        "which shows the address too. Twitch allows this as long as the stream is not better elsewhere and no links "
        "in the chat, the panels or the overlay send viewers away."
    ));
    SecretBox second_box;
    second_box.placeholder = "The stream key of YouTube or the other server";
    second_box.saved = []{ return !DirectStream::second_stream_key().isEmpty(); };
    second_box.save = [](const QString& value){
        QString error;
        DirectStream::set_second_stream_key(value, error);
        return error;
    };
    second_box.forget = []{
        QString error;
        DirectStream::set_second_stream_key(QString(), error);
    };
    second_box.test = DirectStream::test_second_connection;
    second_box.log = &DirectStream::direct_debug();
    second_box.saved_text = "A stream key is saved, encrypted for your Windows account.";
    second_box.none_text = "No stream key is saved.";
    second_box.passed_text = "Tested: this server takes the key.";
    secret_box(second, second_layout, std::move(second_box));
    layout->addWidget(second);

    QPushButton* toggle = button(page, "ppPrimary", QString());
    QLabel* state = label(page, "ppAssistantSmall", QString());
    QLabel* problem = label(page, "ppAssistantProblem", QString());
    QHBoxLayout* row = new QHBoxLayout();
    row->setSpacing(8);
    row->addWidget(toggle);
    row->addWidget(state, 1);
    layout->addLayout(row);
    layout->addWidget(problem);

    const auto redraw = [toggle, state, problem, second]{
        const bool with_second = DirectStream::direct_settings().SECOND != DirectStream::SecondChoice::NONE;
        if (second->isHidden() == with_second){
            second->setVisible(with_second);
        }
        const DirectStream::Status status = DirectStream::status();
        const bool on = DirectStream::running();
        const QString text = on ? tr_ui("Stop the stream") : tr_ui("Start the stream");
        if (toggle->text() != text){
            toggle->setText(text);
        }
        QStringList parts;
        parts << (status.state == DirectStream::State::LIVE
            ? tr_ui("Live %1").arg(duration_text(status.live_ms))
            : DirectStream::state_text(status.state));
        if (on){
            parts << tr_ui("%1 fps").arg(QString::number(status.fps, 'f', 0));
            parts << tr_ui("%1 kbps").arg(QString::number(status.kbps, 'f', 0));
            if (!status.encoder.isEmpty()){
                parts << tr_ui("H.264 on %1").arg(tr_ui(status.encoder));
            }
            if (status.phone){
                parts << (status.picture ? tr_ui("picture of the phone") : tr_ui("no picture of the phone"));
            }else{
                parts << (status.picture ? tr_ui("picture of the card") : tr_ui("no picture of the card"));
            }
            parts << (status.sound ? tr_ui("with sound") : tr_ui("no sound"));
            if (status.overlay){
                parts << tr_ui("overlay");
            }
            if (status.chat){
                parts << tr_ui("chat column");
            }
            if (status.late > 0){
                parts << tr_ui("%1 pictures late").arg(status.late);
            }
            if (status.second != DirectStream::SecondChoice::NONE){
                const bool youtube = status.second == DirectStream::SecondChoice::YOUTUBE;
                parts << (status.second_live
                    ? (youtube ? tr_ui("also live on YouTube") : tr_ui("also live on the other server"))
                    : (youtube ? tr_ui("not on YouTube yet") : tr_ui("not on the other server yet")));
            }
        }
        const QString line = parts.join(QString(" \u00b7 "));
        if (state->text() != line){
            state->setText(line);
        }
        QString error = status.error.isEmpty() ? QString() : QString(QChar(0x2717)) + " " + status.error;
        if (!status.second_error.isEmpty()){
            error += (error.isEmpty() ? QString() : QString("\n")) + QString(QChar(0x2717)) + " " +
                DirectStream::second_name(status.second) + ": " + status.second_error;
        }
        if (problem->text() != error){
            problem->setText(error);
        }
        problem->setVisible(!error.isEmpty());
    };
    QObject::connect(toggle, &QPushButton::clicked, page, [problem, redraw](bool){
        if (DirectStream::running()){
            DirectStream::stop();
        }else{
            DirectStream::save_direct_settings();
            QString error;
            if (!DirectStream::start(error)){
                problem->setText(QString(QChar(0x2717)) + " " + tr_ui("The stream did not start: %1").arg(error));
                problem->setVisible(true);
                return;
            }
        }
        redraw();
    });
    redraw();
    QTimer* timer = new QTimer(page);
    timer->setInterval(1000);
    QObject::connect(timer, &QTimer::timeout, page, redraw);
    timer->start();
    on_language_changed(page, redraw);
}


QWidget* make_twitch_panel(QWidget* parent){
    QVBoxLayout* layout = nullptr;
    QWidget* root = scrolling_page(parent, layout);
    QWidget* page = static_cast<QScrollArea*>(root)->widget();

    QLabel* state = label(page, "ppAssistantTitle", QString());
    layout->addWidget(state);
    layout->addWidget(label(page, "ppCardText",
        "Everything of the Twitch stream is here: with \"Let the chat deviate\" on (tab Settings), a program "
        "with an auto play (the Auto Story of FireRed and LeafGreen) reads the chat while it runs. "
        "The stream itself is at the bottom: AIPlaysAll streams to Twitch without OBS."
    ));
    QLabel* channel_link = label(page, "ppAssistantLink", QString(), true);
    channel_link->setOpenExternalLinks(true);
    layout->addWidget(channel_link);

    //  The settings.
    section(page, layout, "Settings");
    ConfigWidget* options = ConfigWidget::make_from_option(Twitch::global_twitch_settings(), page);
    layout->addWidget(&options->widget());

    //  The stream (AIPlaysAll_DirectStream.h).
    add_direct_stream_section(page, layout);
    layout->addStretch(1);

    QObject::connect(root, &QObject::destroyed, []{
        Twitch::save_global_twitch_settings();
        DirectStream::save_direct_settings();
    });

    const auto refresh = [state, channel_link]{
        const QString channel = QString::fromStdString((std::string)Twitch::global_twitch_settings().CHANNEL).trimmed().toLower();
        state->setText(channel.isEmpty() ? tr_ui("No channel set yet") : tr_ui("Channel: %1").arg(channel));
        channel_link->setVisible(!channel.isEmpty());
        if (!channel.isEmpty()){
            const QString url = "https://www.twitch.tv/" + QString::fromLatin1(QUrl::toPercentEncoding(channel));
            const QString text = "<a href=\"" + url + "\">" + tr_ui("Open the channel").toHtmlEscaped() + "</a> \u00b7 "
                "<a href=\"https://dashboard.twitch.tv/u/" + QString::fromLatin1(QUrl::toPercentEncoding(channel)) +
                "/stream-manager\">" + tr_ui("Stream manager").toHtmlEscaped() + "</a>";
            if (channel_link->text() != text){
                channel_link->setText(text);
            }
        }
    };
    refresh();
    QTimer* timer = new QTimer(page);
    timer->setInterval(1000);
    QObject::connect(timer, &QTimer::timeout, page, refresh);
    timer->start();
    on_language_changed(page, refresh);

    QWidget* debug = debug_page(parent, Twitch::twitch_debug(),
        "What happened with Twitch's chat, newest last: the chat is read while a program with a Twitch stream runs, "
        "and its login, the messages of Twitch (NOTICE) and lost connections come here. \"Test the connection\" "
        "checks the token (whose it is, its scopes, how long it is valid), logs in to the chat and joins your "
        "channel, without saying anything in it. Copy puts the list on the clipboard.",
        []{
            const QString channel = QString::fromStdString((std::string)Twitch::global_twitch_settings().CHANNEL).trimmed().toLower();
            return channel.isEmpty() ? tr_ui("No channel set yet") : tr_ui("Channel: %1").arg(channel);
        },
        [](std::function<void(bool ok)> done){
            run_twitch_test(std::move(done));
        },
        [](QWidget* tab, QVBoxLayout* column){
            //  The chat test (ChatTest): a real chat, no game.
            column->addWidget(label(tab, "ppCardText", tr_ui(
                "Chat test: reads your chat for 10 minutes as a program with a Twitch stream does, without a game. "
                "Type !help, !detour <idea> and !1 in your chat (or let a friend do it) and watch this list and the "
                "overlay. A winner only runs its clock, for at most a minute. Nothing is pressed on a console."
            )));
            QHBoxLayout* row = new QHBoxLayout();
            row->setSpacing(8);
            QPushButton* toggle = button(tab, "ppSecondary", QString());
            QLabel* left = label(tab, "ppAssistantSmall", QString());
            row->addWidget(toggle);
            row->addWidget(left, 1);
            column->addLayout(row);
            const auto redraw = [toggle, left]{
                ChatTest& test = ChatTest::instance();
                const QString text = test.running() ? tr_ui("Stop the chat test") : tr_ui("Start the chat test");
                if (toggle->text() != text){
                    toggle->setText(text);
                }
                left->setText(test.running()
                    ? tr_ui("The chat test runs: %1 s left.").arg(test.seconds_left())
                    : QString());
            };
            QObject::connect(toggle, &QPushButton::clicked, tab, [redraw](bool){
                ChatTest& test = ChatTest::instance();
                if (test.running()){
                    test.stop("stopped with the button.");
                }else{
                    test.start();
                }
                redraw();
            });
            redraw();
            QTimer* clock = new QTimer(tab);
            clock->setInterval(1000);
            QObject::connect(clock, &QTimer::timeout, tab, redraw);
            clock->start();
            on_language_changed(tab, redraw);
        }
    );
    return with_tabs(parent, root, debug, twitch_steps_done(), make_twitch_steps);
}


int run_stream_self_check(QString& log){
    int failed = 0;
    const auto check = [&](bool ok, const QString& what){
        log += (ok ? "  OK      " : "  FAILED  ") + what + "\n";
        if (!ok){
            failed++;
        }
    };
    check(duration_text(3723000) == "1:02:03" && duration_text(65000) == "1:05", "the time of the stream");
    //  Where the game, the overlay and the chat go on the stream.
    {
        const SceneLayout layout_plain = scene_layout(1920, 1080, false);
        check(layout_plain.game == QRect(0, 0, 1920, 1080) && layout_plain.chat.isEmpty(), "the stream: the game fills a picture without the chat");
        check(layout_plain.overlay == QRect(1920 - 600 - 24, 24, 600, 300), "the stream: the overlay in the top right corner");
        const SceneLayout layout_chat = scene_layout(1920, 1080, true);
        const QRect canvas_1080(0, 0, 1920, 1080);
        check(!layout_chat.chat.isEmpty() && layout_chat.chat.right() == 1919 && layout_chat.chat.height() == 1080 && !layout_chat.chat.intersects(layout_chat.game),
            "the stream: the chat is a column on the right, beside the game");
        check(std::abs(layout_chat.game.width() * 9 - layout_chat.game.height() * 16) <= 16 && layout_chat.game.x() == 0,
            "the stream: the game keeps 16:9 beside the chat");
        check(canvas_1080.contains(layout_chat.overlay) && !layout_chat.overlay.intersects(layout_chat.game) && !layout_chat.overlay.intersects(layout_chat.chat),
            "the stream: with the chat, the overlay is under the game");
        const SceneLayout layout_720 = scene_layout(1280, 720, true);
        check(QRect(0, 0, 1280, 720).contains(layout_720.overlay) && QRect(0, 0, 1280, 720).contains(layout_720.chat),
            "the stream: a 720p picture holds everything");
        const SceneLayout layout_none = scene_layout(0, 0, true);
        check(layout_none.game.width() > 0 && layout_none.overlay.width() > 0, "the stream: a picture without a size gives no empty boxes");
        check(chat_url(" #AIPlaysAll ") == "https://www.twitch.tv/popout/aiplaysall/chat?popout=&darkpopout=" && chat_url("").isEmpty(),
            "the address of the chat");
    }
    {
        Twitch::DebugLog debug;
        debug.add("a");
        debug.add("a");
        debug.add("b", true);
        const std::vector<Twitch::DebugLine> lines = debug.lines();
        check(lines.size() == 2 && lines[0].repeats == 2 && lines[1].problem && debug.text().find("(x2)") != std::string::npos,
            "the tab Debug counts a line that comes again");
        const uint64_t version = debug.version();
        debug.clear();
        check(debug.lines().empty() && debug.version() != version, "the tab Debug is cleared");
    }
    //  The picture of the capture card for another installation.
    QString card_log;
    const int card_failed = CardFeed::run_card_feed_self_check(card_log);
    log += card_log;
    failed += card_failed;
    //  The stream itself.
    QString direct_log;
    const int direct_failed = DirectStream::run_direct_stream_self_check(direct_log);
    log += direct_log;
    failed += direct_failed;
    return failed;
}



}
}
}
