/*  AIPlaysAll OBS: the tab "Steps" of the panels OBS and Twitch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What a user does once to connect OBS and Twitch's chat, as numbered
 *  steps. Each step says whether it is done (green), is the next one (the
 *  accent), went wrong (red, with why), or is optional; it is checked again
 *  twice a second, so a step turns green as soon as it is done. Where it
 *  helps, a step has its own field or button (the password, the channel,
 *  the token, the test), so nothing has to be looked up in another tab.
 *
 */

#include <initializer_list>
#include <vector>
#include <QDesktopServices>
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
#include "AIPlaysAll_TwitchStream.h"
#include "AIPlaysAll_Obs.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Obs{

namespace{

const char* const OBS_DOWNLOAD_URL = "https://obsproject.com/download";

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

bool obs_installed(){
    const QString path = QString::fromStdString(obs_settings().OBS_PATH);
    return obs().connected() || (!path.isEmpty() && QFileInfo::exists(path));
}

//  OBS answered at all (with or without the right password).
bool obs_answers(){
    switch (obs().status().state){
    case State::NO_PASSWORD:
    case State::WRONG_PASSWORD:
    case State::READY:
    case State::STARTING:
    case State::LIVE:
    case State::RECONNECTING:
    case State::STOPPING:
        return true;
    default:
        return false;
    }
}

//  The steps of OBS, in their order (the panel has one card for each).
std::vector<StepStatus> obs_steps(){
    std::vector<StepStatus> out(6);
    const Status& s = obs().status();

    //  1. OBS is there.
    if (obs_installed()){
        out[0].state = StepState::DONE;
    }else{
        out[0].note = tr_ui("OBS is not at the place in the tab Settings (%1).").arg(QString::fromStdString(obs_settings().OBS_PATH));
    }

    //  2. Its WebSocket server is on.
    if (obs_answers()){
        out[1].state = StepState::DONE;
    }else if (!obs_settings().CONNECT){
        out[1].state = StepState::PROBLEM;
        out[1].note = tr_ui("\"Connect to OBS\" is off in the tab Settings.");
    }else if (s.state == State::NO_OBS && !s.error.isEmpty()){
        out[1].state = StepState::PROBLEM;
        out[1].note = s.error;
    }

    //  3. The password.
    if (obs().connected()){
        out[2].state = StepState::DONE;
        out[2].note = obs_password().isEmpty() ? tr_ui("OBS asks for no password.") : QString();
    }else if (s.state == State::WRONG_PASSWORD){
        out[2].state = StepState::PROBLEM;
        out[2].note = tr_ui("The saved password is wrong: copy it again from OBS.");
    }else if (s.state == State::NO_PASSWORD){
        out[2].state = StepState::PROBLEM;
        out[2].note = tr_ui("OBS asks for a password, and none is saved.");
    }else if (!obs_password().isEmpty()){
        out[2].note = tr_ui("A password is saved; it is tried once OBS answers.");
    }

    //  4. OBS streams to Twitch (the last test saw where).
    const QString service = last_obs_service();
    if (service.compare("Twitch", Qt::CaseInsensitive) == 0){
        out[3].state = StepState::DONE;
    }else if (service == "custom"){
        out[3].state = StepState::DONE;
        out[3].note = tr_ui("OBS streams to a server of its own; that works too.");
    }else if (!service.isEmpty()){
        out[3].state = StepState::PROBLEM;
        out[3].note = tr_ui("OBS streams to \"%1\", not to Twitch.").arg(service);
    }else{
        out[3].note = tr_ui("The test below checks this.");
    }

    //  5. The test.
    switch (last_obs_test()){
    case 1:
        out[4].state = StepState::DONE;
        break;
    case 0:
        out[4].state = StepState::PROBLEM;
        out[4].note = tr_ui("The test failed: the tab Debug says why and what to do.");
        break;
    default:
        break;
    }

    //  6. The scene (optional).
    out[5].state = StepState::OPTIONAL_STEP;
    return out;
}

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

    //  4. OBS.
    if (obs_steps_done()){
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


bool obs_steps_done(){
    //  (Steps 1 to 3; once connected, or with a password saved, it was set up.)
    return obs_installed() && (obs().connected() || !obs_password().isEmpty());
}

bool twitch_steps_done(){
    return !QString::fromStdString((std::string)Twitch::global_twitch_settings().CHANNEL).trimmed().isEmpty() &&
        last_twitch_test() != 0 &&
        (!Twitch::twitch_token().empty() || last_twitch_test() == 1);
}


QWidget* make_obs_steps(QWidget* parent, std::function<void(PanelTab)> show_tab){
    QVBoxLayout* layout = nullptr;
    QWidget* root = steps_page(parent, layout,
        "Do these steps once, in this order. Each step turns green as soon as AIPlaysAll sees that it is done."
    );
    QWidget* page = static_cast<QScrollArea*>(root)->widget();
    std::vector<StepCard> cards;

    cards.emplace_back(page, layout, 1, "Install OBS Studio",
        "OBS Studio 28 or newer (free). AIPlaysAll looks for it at the place in the tab Settings."
    );
    {
        QPushButton* download = step_button(page, "Download OBS");
        QPushButton* open = step_button(page, "Open OBS");
        cards.back().add(button_row({download, open}));
        QObject::connect(download, &QPushButton::clicked, download, [](bool){
            QDesktopServices::openUrl(QUrl(OBS_DOWNLOAD_URL));
        });
        QObject::connect(open, &QPushButton::clicked, open, [](bool){
            obs().open_obs();
        });
    }

    cards.emplace_back(page, layout, 2, "Turn on OBS's WebSocket server",
        "In OBS: <b>Tools &gt; WebSocket Server Settings</b>, tick <b>Enable WebSocket server</b> and press "
        "<b>Apply</b>. The port there must be the same as in the tab Settings (4455 unless you changed it)."
    );

    cards.emplace_back(page, layout, 3, "Save the password of OBS",
        "In the same window of OBS: <b>Show Connect Info</b>, copy the <b>Server Password</b> and paste it here. "
        "It is kept encrypted for your Windows account."
    );
    {
        QVBoxLayout* box = new QVBoxLayout();
        box->setSpacing(6);
        add_obs_password_box(page, box);
        cards.back().add(box);
    }

    cards.emplace_back(page, layout, 4, "Link your Twitch account in OBS",
        "In OBS: <b>Settings &gt; Stream</b>, Service <b>Twitch</b>, then <b>Connect Account</b> and log in to "
        "Twitch. OBS streams to Twitch itself; AIPlaysAll only starts and stops it."
    );

    cards.emplace_back(page, layout, 5, "Test the connection",
        "AIPlaysAll connects to OBS step by step and checks the password and where OBS streams to."
    );
    test_row(cards.back(), page, run_obs_test, show_tab);

    cards.emplace_back(page, layout, 6, "Put AIPlaysAll in OBS's scene",
        "In the tab Settings: <b>Add the overlay to OBS</b> puts the chat's vote and the timer in the scene. "
        "Then <b>Start stream</b> in the top bar starts the stream."
    );
    {
        QPushButton* settings = step_button(page, "Open the tab Settings");
        cards.back().add(button_row({settings}));
        QObject::connect(settings, &QPushButton::clicked, settings, [show_tab](bool){
            show_tab(PanelTab::SETTINGS);
        });
    }
    layout->addStretch(1);

    keep_fresh(page, cards, obs_steps);
    return root;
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

    cards.emplace_back(page, layout, 2, "Make a token and save it",
        "To answer in the chat, AIPlaysAll needs a token of the account that answers (your channel, or a second "
        "account for a bot), with the scopes <b>chat:read</b> and <b>chat:edit</b>. The link shows how to make "
        "one; paste it here. It is kept encrypted, never in the settings or the log."
    );
    {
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

    cards.emplace_back(page, layout, 4, "Set up OBS",
        "OBS sends the picture to Twitch: click the OBS logo in the top bar and follow its steps."
    );

    cards.emplace_back(page, layout, 5, "Turn on \"Let the chat deviate\"",
        "In the tab Settings: with <b>Let the chat deviate</b> on, the chat votes on detours while a program with "
        "an auto play runs (the AutoStory of FireRed and LeafGreen). The rest of the stream is set there too."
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
