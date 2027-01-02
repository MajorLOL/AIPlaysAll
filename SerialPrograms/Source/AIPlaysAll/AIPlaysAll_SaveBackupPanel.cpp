/*  AIPlaysAll Save Backup Panel
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stdint.h>
#include <algorithm>
#include <exception>
#include <functional>
#include <initializer_list>
#include <utility>
#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QPointer>
#include <QPushButton>
#include <QSaveFile>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include "Common/Qt/Options/ConfigWidget.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/PersistentSettings.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_NetConsoles.h"
#include "AIPlaysAll_Panel.h"
#include "AIPlaysAll_SaveBackup.h"
#include "AIPlaysAll_SaveBackupPanel.h"
#include "AIPlaysAll_SwitchSaves.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


QString SaveSource::label() const{
    if (!modded_switch){
        return tr_ui("%1 (built-in mGBA)").arg(game);
    }
    return owner.isEmpty()
        ? tr_ui("%1 (modded Switch, for all users)").arg(game)
        : tr_ui("%1, %2 (modded Switch)").arg(game, owner);
}


namespace{

QStringList newest_first(const QString& folder, const QString& ending){
    QStringList copies = save_copies_in(QDir(folder), ending);
    std::reverse(copies.begin(), copies.end());
    return copies;
}
QStringList folders_in(const QString& folder){
    return QDir(folder).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase);
}

const char* const SWITCH_FOLDER = "Modded Switch";

}

std::vector<SaveSource> save_sources(const QString& root, const QString& open_game){
    std::vector<SaveSource> ret;
    bool has_open = open_game.isEmpty();
    for (const QString& name : folders_in(root)){
        SaveSource source;
        source.game = name;
        source.folder = root + name + "/";
        source.copies = newest_first(source.folder, ".sav");
        if (!source.copies.isEmpty() || name == open_game){
            has_open |= name == open_game;
            ret.push_back(std::move(source));
        }
    }
    if (!has_open){
        SaveSource source;
        source.game = open_game;
        source.folder = root + open_game + "/";
        ret.push_back(std::move(source));
    }
    const QString switch_root = root + SWITCH_FOLDER + "/";
    for (const QString& game : folders_in(switch_root)){
        std::string name;
        const std::string title_id = SwitchSaves::id_in(game.toStdString(), 16, &name);
        if (title_id.empty()){
            continue;
        }
        for (const QString& owner : folders_in(switch_root + game)){
            std::string user;
            SaveSource source;
            source.modded_switch = true;
            source.game = QString::fromStdString(name);
            source.title_id = title_id;
            if (!SwitchSaves::id_in(owner.toStdString(), 8, &user).empty()){
                source.owner = QString::fromStdString(user);
            }
            source.folder = switch_root + game + "/" + owner + "/";
            source.copies = newest_first(source.folder, ".zip");
            if (!source.copies.isEmpty()){
                ret.push_back(std::move(source));
            }
        }
    }
    return ret;
}



namespace{

const char* const FTPSRV_PAGE = "https://github.com/ITotalJustice/ftpsrv/releases/latest";
const char* const JKSV_PAGE = "https://github.com/J-D-K/JKSV/releases/latest";

//  A text that is already translated, or the name of a game: never as HTML, and
//  never translated again.
QLabel* plain_label(QWidget* parent, const char* name, const QString& text){
    QLabel* label = new QLabel(parent);
    label->setObjectName(name);
    label->setProperty("ppNoTranslate", true);
    label->setTextFormat(Qt::PlainText);
    label->setText(text);
    label->setWordWrap(true);
    if (QString(name) == "ppCardTitle"){
        QFont font = label->font();
        font.setBold(true);
        label->setFont(font);
    }
    return label;
}
QPushButton* text_button(QWidget* parent, const char* name, const QString& text, bool primary = false){
    QPushButton* button = new QPushButton(text, parent);
    button->setObjectName(primary ? "ppPrimary" : "ppSecondary");
    button->setProperty("ppSaves", name);
    return button;
}
QHBoxLayout* row_of(const std::vector<QWidget*>& widgets, bool to_the_right){
    QHBoxLayout* row = new QHBoxLayout();
    row->setSpacing(8);
    if (to_the_right){
        row->addStretch(1);
    }
    for (QWidget* widget : widgets){
        row->addWidget(widget);
    }
    if (!to_the_right){
        row->addStretch(1);
    }
    return row;
}

class Page : public QWidget{
public:
    Page(QWidget* parent, const char* name)
        : QWidget(parent)
        , layout(new QVBoxLayout(this))
    {
        setObjectName(name);
        layout->setContentsMargins(0, 0, 8, 0);
        layout->setSpacing(10);
        setMinimumWidth(460);
    }
    QVBoxLayout* const layout;
};

//  In the panel of the window of "in", in place of the page that is there; in
//  a window of its own only where there is no panel.
void show_page(QWidget* in, const QString& title, const std::function<Page*(QWidget* parent)>& make){
    PanelOverlay* panel = PanelOverlay::of(in);
    if (panel != nullptr){
        QWidget* page = make(panel);
        PanelOverlay::Options options;
        options.own = true;
        panel->show_panel(title, page, options);
        if (panel->content() != page){
            //  The panel has to stay open for something else (an update).
            delete page;
        }
        return;
    }
    QDialog* dialog = new QDialog(in);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(title);
    dialog->resize(640, 620);
    QVBoxLayout* layout = new QVBoxLayout(dialog);
    layout->addWidget(make(dialog));
    dialog->show();
}
void close_page(QWidget* page){
    if (PanelOverlay* panel = PanelOverlay::of(page)){
        panel->hide_panel();
    }else if (QDialog* dialog = qobject_cast<QDialog*>(page->window())){
        dialog->close();
    }
}
//  What stays when this page goes: where the next one is opened.
QWidget* home_of(QWidget* page){
    PanelOverlay* panel = PanelOverlay::of(page);
    return panel != nullptr ? panel->parentWidget() : page->window()->parentWidget();
}
//  Another page in place of this one. Later: it is a button of this page that
//  asks for it.
void go_on(QWidget* page, std::function<void(QWidget* in)> next){
    QWidget* home = home_of(page);
    if (home == nullptr){
        return;
    }
    const bool in_panel = PanelOverlay::of(page) != nullptr;
    QTimer::singleShot(0, home, [home, in_panel, old = QPointer<QWidget>(page), next = std::move(next)]{
        if (!in_panel && old != nullptr){
            close_page(old);
        }
        next(home);
    });
}

QString size_text(qint64 bytes){
    return QLocale().formattedDataSize(bytes, bytes < 1000000 ? 0 : 1, QLocale::DataSizeTraditionalFormat);
}

QString status_text(const SwitchSaves::Status& status){
    using SwitchSaves::State;
    switch (status.state){
    case State::OFF:
        return tr_ui("The copies of a modded Switch are off.");
    case State::WITHOUT_ADDRESS:
        return tr_ui("The address of the Switch is not filled in yet.");
    case State::CONNECTING:
        return tr_ui("Looking for ftpsrv on the Switch...");
    case State::NO_CONNECTION:
        return status.text;
    case State::READY:
        return tr_ui("Connected. No game is open.");
    case State::PLAYING:
        return tr_ui("Connected. %1 is open: its save is copied when it is closed.").arg(status.text);
    case State::COPYING:
        return status.of == 0
            ? tr_ui("Copying the save of %1...").arg(status.text)
            : tr_ui("Copying the save of %1... (%2 of %3)").arg(
                status.text, QString::number((qulonglong)status.at), QString::number((qulonglong)status.of)
            );
    }
    return QString();
}
//  The line with the status, for as long as its page is there.
QLabel* status_label(QWidget* page){
    QLabel* label = plain_label(page, "ppCardText", status_text(SwitchSaves::status()));
    label->setProperty("ppSaves", "status");
    QTimer* timer = new QTimer(label);
    QObject::connect(timer, &QTimer::timeout, label, [label]{
        const QString text = status_text(SwitchSaves::status());
        if (label->text() != text){
            label->setText(text);
        }
    });
    timer->start(500);
    return label;
}

//  The answer of the thread of the Switch, on the thread of the window.
std::function<void(const SwitchSaves::Answer&)> answer_to(
    QWidget* page, std::function<void(const SwitchSaves::Answer&)> then
){
    return [page = QPointer<QWidget>(page), then = std::move(then)](const SwitchSaves::Answer& answer){
        QMetaObject::invokeMethod(qApp, [page, then, answer]{
            if (page != nullptr){
                then(answer);
            }
        }, Qt::QueuedConnection);
    };
}


//  ---------------------------------------------------------------------
//  The list
//  ---------------------------------------------------------------------

void show_list(QWidget* in, const QString& folder, const QString& message);
void show_switch_setup(QWidget* in);

//  "Put it back?": the game that is open starts anew.
void show_put_back(QWidget* in, const SaveSource& source, const QString& copy){
    show_page(in, tr_ui("Put this save back"), [&](QWidget* parent){
        Page* page = new Page(parent, "ppSavesPutBack");
        page->layout->addWidget(plain_label(page, "ppCardTitle", source.game + ", " + save_copy_time_text(copy)));
        page->layout->addWidget(plain_label(page, "ppCardText", tr_ui(
            "The game in the built-in mGBA starts anew with this save. What is saved in it now is copied first, so you can "
            "always come back to that."
        )));
        page->layout->addStretch(1);
        QPushButton* back = text_button(page, "back", tr_ui("Back"));
        QPushButton* put = text_button(page, "put", tr_ui("Put it back"), true);
        QObject::connect(back, &QPushButton::clicked, page, [page, folder = source.folder]{
            go_on(page, [folder](QWidget* home){ show_list(home, folder, QString()); });
        });
        QObject::connect(put, &QPushButton::clicked, page, [page, put, source, copy]{
            put->setEnabled(false);
            QApplication::setOverrideCursor(Qt::WaitCursor);
            QString problem;
            try{
                problem = put_back_emulator_save(global_logger_tagged(), source.game, source.folder + copy);
            }catch (const std::exception& e){
                problem = tr_ui("The save could not be put back: %1").arg(e.what());
            }
            QApplication::restoreOverrideCursor();
            const QString message = problem.isEmpty()
                ? tr_ui("Done. The game started anew with the save of %1.").arg(save_copy_time_text(copy))
                : problem;
            go_on(page, [folder = source.folder, message](QWidget* home){ show_list(home, folder, message); });
        });
        page->layout->addLayout(row_of({back, put}, true));
        return page;
    });
}


class ListPage final : public Page{
public:
    ListPage(QWidget* parent, const QString& root, const QString& open_game, const QString& folder, const QString& message)
        : Page(parent, "ppSavesList")
        , m_root(root)
        , m_open_game(open_game)
    {
        m_empty = plain_label(this, "ppCardText", tr_ui(
            "There are no copies yet. Of a game in the built-in mGBA the first one is made soon after you save in the game. A "
            "modded Switch has to be set up first. An ordinary Switch and other consoles give their saves to nobody, so there is "
            "nothing to copy there."
        ));
        layout->addWidget(m_empty);
        m_which = new QComboBox(this);
        m_which->setProperty("ppNoTranslate", true);
        layout->addWidget(m_which);
        m_list = new QListWidget(this);
        m_list->setProperty("ppNoTranslate", true);
        m_list->setMinimumHeight(190);
        layout->addWidget(m_list, 1);
        m_about = plain_label(this, "ppCardText", QString());
        layout->addWidget(m_about);
        m_message = plain_label(this, "ppCardTitle", message);
        m_message->setProperty("ppSaves", "message");
        m_message->setVisible(!message.isEmpty());
        layout->addWidget(m_message);

        m_open = text_button(this, "folder", tr_ui("Open the folder"));
        m_now = text_button(this, "now", tr_ui("Copy the save now"));
        m_back = text_button(this, "use", QString(), true);
        layout->addLayout(row_of({m_open, m_now, m_back}, true));

        layout->addWidget(plain_label(this, "ppCardTitle", tr_ui("Modded Switch (experimental)")));
        layout->addWidget(status_label(this));
        m_all = text_button(this, "all", tr_ui("Copy every save now"));
        QPushButton* setup = text_button(this, "setup", tr_ui("Set up the modded Switch"));
        layout->addLayout(row_of({m_all, setup}, false));

        connect(m_which, &QComboBox::currentIndexChanged, this, [this]{ show_copies(); });
        connect(m_list, &QListWidget::currentRowChanged, this, [this]{ show_buttons(); });
        connect(m_open, &QPushButton::clicked, this, [this]{
            if (const SaveSource* source = chosen()){
                QDir().mkpath(source->folder);
                QDesktopServices::openUrl(QUrl::fromLocalFile(source->folder));
            }
        });
        connect(m_now, &QPushButton::clicked, this, [this]{
            if (const SaveSource* source = chosen()){
                const QString problem = copy_emulator_save_now(global_logger_tagged(), source->game);
                fill(source->folder);
                say(problem.isEmpty() ? tr_ui("The newest copy is the save as it is now.") : problem);
            }
        });
        connect(m_back, &QPushButton::clicked, this, [this]{ use_copy(); });
        connect(m_list, &QListWidget::itemActivated, this, [this]{
            //  A double-click does what the button does.
            if (m_back->isEnabled()){
                use_copy();
            }
        });
        connect(m_all, &QPushButton::clicked, this, [this]{
            m_all->setEnabled(false);
            say(QString());
            SwitchSaves::copy_all(answer_to(this, [this](const SwitchSaves::Answer& answer){
                m_all->setEnabled(true);
                const SaveSource* source = chosen();
                fill(source == nullptr ? QString() : source->folder);
                say(answer.text);
            }));
        });
        connect(setup, &QPushButton::clicked, this, [this]{
            go_on(this, [](QWidget* home){ show_switch_setup(home); });
        });

        fill(folder);
    }

private:
    const SaveSource* chosen() const{
        const int at = m_which->currentIndex();
        return at >= 0 && (size_t)at < m_sources.size() ? &m_sources[(size_t)at] : nullptr;
    }
    QString chosen_copy() const{
        const SaveSource* source = chosen();
        const int row = m_list->currentRow();
        return source != nullptr && row >= 0 && row < source->copies.size() ? source->copies[row] : QString();
    }

    //  "folder": the one to show; empty or gone: the first.
    void fill(const QString& folder){
        const QString wanted = folder;      //  (It can be one of m_sources.)
        m_sources = save_sources(m_root, m_open_game);
        {
            const QSignalBlocker quiet(m_which);
            m_which->clear();
            int show = 0;
            for (const SaveSource& source : m_sources){
                if (source.folder == wanted){
                    show = m_which->count();
                }
                m_which->addItem(source.label());
            }
            m_which->setCurrentIndex(m_sources.empty() ? -1 : show);
        }
        const bool any = !m_sources.empty();
        m_empty->setVisible(!any);
        for (QWidget* widget : std::initializer_list<QWidget*>{m_which, m_list, m_about, m_open, m_back}){
            widget->setVisible(any);
        }
        show_copies();
    }
    void show_copies(){
        {
            const QSignalBlocker quiet(m_list);
            m_list->clear();
            if (const SaveSource* source = chosen()){
                for (const QString& copy : source->copies){
                    m_list->addItem(save_copy_time_text(copy) + "    " + size_text(QFileInfo(source->folder + copy).size()));
                }
                m_list->setCurrentRow(source->copies.isEmpty() ? -1 : 0);
            }
        }
        show_buttons();
    }
    void show_buttons(){
        const SaveSource* source = chosen();
        const bool modded = source != nullptr && source->modded_switch;
        m_now->setVisible(source != nullptr && !modded);
        m_back->setText(modded ? tr_ui("Send this copy to the Switch") : tr_ui("Put this save back"));
        m_back->setEnabled(!m_sending && !chosen_copy().isEmpty());
        m_about->setText(modded
            ? tr_ui("A copy goes to the SD card of the Switch. There the save manager JKSV puts it into the game.")
            : tr_ui("The game has to be open in the built-in mGBA. It starts anew with the save that you put back.")
        );
    }
    void say(const QString& text){
        m_message->setText(text);
        m_message->setVisible(!text.isEmpty());
    }

    void use_copy(){
        const SaveSource* source = chosen();
        const QString copy = chosen_copy();
        if (source == nullptr || copy.isEmpty()){
            return;
        }
        if (!source->modded_switch){
            go_on(this, [source = *source, copy](QWidget* home){ show_put_back(home, source, copy); });
            return;
        }
        m_sending = true;
        show_buttons();
        say(tr_ui("Sending it to the Switch..."));
        SwitchSaves::send_to_jksv(
            source->folder + copy, source->game.toStdString(), source->title_id, source->owner,
            answer_to(this, [this](const SwitchSaves::Answer& answer){
                m_sending = false;
                show_buttons();
                say(answer.text);
            })
        );
    }

    const QString m_root;
    const QString m_open_game;
    std::vector<SaveSource> m_sources;
    bool m_sending = false;

    QLabel* m_empty;
    QComboBox* m_which;
    QListWidget* m_list;
    QLabel* m_about;
    QLabel* m_message;
    QPushButton* m_open;
    QPushButton* m_now;
    QPushButton* m_back;
    QPushButton* m_all;
};

void show_list(QWidget* in, const QString& folder, const QString& message){
    show_page(in, tr_ui("Copies of your saves"), [&](QWidget* parent) -> Page*{
        return new ListPage(
            parent, QString::fromStdString(save_copies_folder()), open_emulator_game(), folder, message
        );
    });
}


//  ---------------------------------------------------------------------
//  The modded Switch
//  ---------------------------------------------------------------------

//  Empty, or why not.
QString save_switch_config(const QString& path, const QString& address){
    SaveBackupOption& option = *GlobalSettings::instance().SAVE_BACKUPS;
    std::string user = QString::fromStdString(std::string(option.SWITCH_USER)).trimmed().toStdString();
    if (user.empty()){
        user = "aiplaysall";
    }
    std::string password = option.SWITCH_PASSWORD;
    if (password.empty()){
        password = SwitchSaves::make_password();
    }
    const std::string text = SwitchSaves::ftpsrv_config(user, password, option.SWITCH_PORT);
    QSaveFile file(path);
    const bool saved = file.open(QIODevice::WriteOnly) &&
        file.write(text.data(), (qint64)text.size()) == (qint64)text.size() && file.commit();
    if (!saved){
        return tr_ui("The file could not be written: %1").arg(file.errorString());
    }
    (void)option.SWITCH_USER.set(user);
    (void)option.SWITCH_PASSWORD.set(password);
    (void)option.SWITCH_HOST.set(address.toStdString());
    option.SWITCH_ON = true;
    if (option.HOURS == 0){
        (void)option.HOURS.set(1);
    }
    try{
        PERSISTENT_SETTINGS().write();
    }catch (const std::exception& e){
        return tr_ui("The settings could not be written: %1").arg(e.what());
    }
    return QString();
}

Page* make_switch_setup(QWidget* parent){
    Page* page = new Page(parent, "ppSavesSwitch");
    const auto text = [page](const QString& line){
        page->layout->addWidget(plain_label(page, "ppCardText", line));
    };
    text(tr_ui(
        "Only for a Switch with custom firmware (Atmosphere). An ordinary Switch gives its saves to nobody. You do this once, in "
        "the installation of that Switch. It was not tried on a real Switch yet."
    ));
    text(tr_ui(
        "1. Download switch_sysmod.zip of ftpsrv, which lets AIPlaysAll read the saves, and JKSV.nro of JKSV, which puts a save "
        "back. Both are free programs of other people."
    ));
    QPushButton* ftpsrv = text_button(page, "ftpsrv", tr_ui("Page of ftpsrv"));
    QPushButton* jksv = text_button(page, "jksv", tr_ui("Page of JKSV"));
    QObject::connect(ftpsrv, &QPushButton::clicked, page, []{ QDesktopServices::openUrl(QUrl(FTPSRV_PAGE)); });
    QObject::connect(jksv, &QPushButton::clicked, page, []{ QDesktopServices::openUrl(QUrl(JKSV_PAGE)); });
    page->layout->addLayout(row_of({ftpsrv, jksv}, false));
    text(tr_ui(
        "2. Switch the console off and put its SD card in the computer. Unzip switch_sysmod.zip onto the card, and put JKSV.nro in "
        "the folder \"switch\" there."
    ));
    text(tr_ui(
        "3. Type the address of the Switch (on the Switch: System Settings, Internet) and make config.ini, with a password of its "
        "own. Save it on the card in the folder \"config\", \"ftpsrv\"."
    ));
    QLineEdit* address = new QLineEdit(page);
    address->setPlaceholderText("192.168.1.90");
    {
        QString host = QString::fromStdString(std::string(GlobalSettings::instance().SAVE_BACKUPS->SWITCH_HOST)).trimmed();
        int port = 0;
        if (host.isEmpty()){
            (void)sysbot_address(host, port);
        }
        address->setText(host);
    }
    QPushButton* make = text_button(page, "config", tr_ui("Make config.ini"), true);
    {
        QHBoxLayout* row = new QHBoxLayout();
        row->setSpacing(8);
        row->addWidget(address, 1);
        row->addWidget(make);
        page->layout->addLayout(row);
    }
    QLabel* message = plain_label(page, "ppCardTitle", QString());
    message->setProperty("ppSaves", "message");
    message->hide();
    page->layout->addWidget(message);
    text(tr_ui("4. Put the card back and start the Switch. When it works, this says that it is connected:"));
    page->layout->addWidget(status_label(page));
    text(tr_ui(
        "Who has the password and is on your home network can read and change the files on the SD card. Never open ftpsrv to the "
        "internet."
    ));
    page->layout->addStretch(1);

    const auto say = [message](const QString& line){
        message->setText(line);
        message->setVisible(!line.isEmpty());
    };
    QObject::connect(make, &QPushButton::clicked, page, [page, address, say]{
        const QString host = address->text().trimmed();
        if (host.isEmpty()){
            say(tr_ui("Type the address of the Switch first."));
            address->setFocus();
            return;
        }
        const QPointer<QWidget> there(page);
        const QString path = QFileDialog::getSaveFileName(
            page, tr_ui("Make config.ini"),
            QDir(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)).filePath("config.ini"), "config.ini (*.ini)"
        );
        if (path.isEmpty() || there == nullptr){
            return;
        }
        const QString problem = save_switch_config(path, host);
        say(problem.isEmpty()
            ? tr_ui("Saved as %1, and the settings of AIPlaysAll are filled in.").arg(QDir::toNativeSeparators(path))
            : problem
        );
    });
    QPushButton* back = text_button(page, "back", tr_ui("Back to the copies"));
    QObject::connect(back, &QPushButton::clicked, page, [page]{
        go_on(page, [](QWidget* home){ show_list(home, QString(), QString()); });
    });
    page->layout->addLayout(row_of({back}, true));
    return page;
}

void show_switch_setup(QWidget* in){
    show_page(in, tr_ui("Set up the modded Switch"), [](QWidget* parent){ return make_switch_setup(parent); });
}

}


void show_save_copies(QWidget* in){
    show_list(in, QString(), QString());
}



class SaveCopiesWidget : public QWidget, public ConfigWidget{
public:
    using ParentState = SaveCopiesOption;

    SaveCopiesWidget(QWidget& parent, SaveCopiesOption& value)
        : QWidget(&parent)
        , ConfigWidget(value, *this)
    {
        QVBoxLayout* layout = new QVBoxLayout(this);
        layout->setContentsMargins(5, 5, 5, 5);
        QLabel* text = new QLabel(tr_ui(
            "AIPlaysAll copies your saves by itself, so that you can always go back to an older one: of games in the built-in mGBA, "
            "and of a modded Switch. An ordinary Switch gives its saves to nobody."
        ), this);
        text->setWordWrap(true);
        layout->addWidget(text);
        QHBoxLayout* row = new QHBoxLayout();
        QPushButton* button = new QPushButton(tr_ui("See the copies and go back to one"), this);
        button->setObjectName("ppSavesOpen");
        row->addWidget(button);
        row->addStretch(1);
        layout->addLayout(row);
        connect(button, &QPushButton::clicked, this, [this]{ show_save_copies(this); });
    }
};



//  ---------------------------------------------------------------------
//  The check
//  ---------------------------------------------------------------------

int run_save_copies_panel_check(const QString& folder, QString& log){
    int failed = 0;
    const auto check = [&](bool ok, const QString& what){
        log += QString(ok ? "  ok: " : "  FAILED: ") + what + "\n";
        if (!ok){
            failed++;
        }
    };

    //  Copies of our own, in a folder that goes away again.
    QTemporaryDir temp;
    const QString root = temp.path() + "/";
    const auto write = [&](const QString& path, qint64 bytes){
        QDir().mkpath(QFileInfo(root + path).path());
        QFile file(root + path);
        return file.open(QIODevice::WriteOnly) && file.write(QByteArray(bytes, 'x')) == bytes;
    };
    bool written = true;
    for (const char* copy : {"20261230-190501000001", "20261231-081500000001", "20270101-234418000001"}){
        written &= write(QString("Pokemon FireRed/") + copy + ".sav", 131072);
        written &= write(QString("Pokemon FireRed/") + copy + "-Runs.jsonl", 100);
    }
    written &= write("Modded Switch/Pokemon Violet [01008F6008C5E000]/Ash [11112222]/20270101-120000000001.zip", 1400000);
    written &= write("Modded Switch/Pokemon Violet [01008F6008C5E000]/Mi[st]y [99990000]/20270101-120001000001.zip", 1400000);
    written &= write("Modded Switch/Animal Crossing New Horizons [01006F8002326000]/device/20261224-200000000001.zip", 9000000);
    written &= write("Something else/readme.txt", 10);
    check(written, "the copies are written");

    const std::vector<SaveSource> sources = save_sources(root, "Pokemon Emerald");
    check(sources.size() == 5, "the saves with copies, and the game that is open: " + QString::number((qulonglong)sources.size()));
    if (sources.size() == 5){
        check(
            sources[0].game == "Pokemon FireRed" && sources[0].copies.size() == 3 && sources[0].copies[0].startsWith("20270101"),
            "the newest copy is the first"
        );
        check(sources[1].game == "Pokemon Emerald" && sources[1].copies.isEmpty(), "the open game, without a copy");
        check(sources[2].modded_switch && sources[2].owner.isEmpty() && sources[2].title_id == "01006F8002326000", "a save of no user");
        check(sources[3].owner == "Ash" && sources[4].owner == "Mi[st]y" && sources[4].game == "Pokemon Violet", "the users of the Switch");
    }

    QWidget host;
    host.setAttribute(Qt::WA_DontShowOnScreen, true);
    host.resize(1100, 860);
    PanelOverlay* panel = new PanelOverlay(&host);
    host.show();
    const auto let_run = []{
        for (int c = 0; c < 3; c++){
            QApplication::processEvents();
            QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        }
    };
    const auto shows = [&](const char* page){
        let_run();
        return panel->is_open() && panel->content() != nullptr && panel->content()->objectName() == page;
    };
    const auto save_picture = [&](const char* file){
        if (!folder.isEmpty()){
            let_run();
            host.grab().save(folder + "/" + file);
        }
    };
    const auto button = [&](const char* name) -> QPushButton*{
        for (QPushButton* each : panel->content()->findChildren<QPushButton*>()){
            if (each->property("ppSaves").toString() == name){
                return each;
            }
        }
        return nullptr;
    };
    const auto press = [&](const char* name){
        QPushButton* found = button(name);
        check(found != nullptr && found->isEnabled(), QString("the button \"%1\" can be pressed").arg(name));
        if (found != nullptr){
            found->click();
        }
        let_run();
    };
    const auto message = [&]{
        for (const QLabel* label : panel->content()->findChildren<QLabel*>()){
            if (label->property("ppSaves").toString() == "message"){
                return label->text();
            }
        }
        return QString();
    };
    const auto show = [&](const QString& from, const QString& open_game){
        show_page(&host, tr_ui("Copies of your saves"), [&](QWidget* parent) -> Page*{
            return new ListPage(parent, from, open_game, QString(), QString());
        });
    };

    //  The page with nothing in it, and the one that sets the Switch up.
    show(root + "nothing/", QString());
    check(shows("ppSavesList") && panel->content()->findChild<QComboBox*>()->isHidden(), "without copies it says so");
    save_picture("save-copies-none.png");
    press("setup");
    check(shows("ppSavesSwitch"), "how to set up the modded Switch");
    save_picture("save-copies-switch.png");
    if (shows("ppSavesSwitch")){
        panel->content()->findChild<QLineEdit*>()->clear();
        press("config");
        check(!message().isEmpty(), "config.ini needs the address");
    }

    //  The list.
    show(root, QString());
    check(shows("ppSavesList"), "the list opens in the panel of the window");
    if (shows("ppSavesList")){
        QComboBox* which = panel->content()->findChild<QComboBox*>();
        QListWidget* list = panel->content()->findChild<QListWidget*>();
        check(which->count() == 4 && list->count() == 3 && list->currentRow() == 0, "four saves, and three copies of the first");
        check(panel->content()->width() <= panel->content()->parentWidget()->width(), "it fits in the card");
        save_picture("save-copies-list.png");
        press("now");
        check(!message().isEmpty(), "a game that is not open cannot be copied: " + message());
        list->setCurrentRow(2);
        press("use");
        check(shows("ppSavesPutBack"), "it asks before it puts a save back");
        save_picture("save-copies-put-back.png");
    }
    if (shows("ppSavesPutBack")){
        press("put");
        check(shows("ppSavesList") && !message().isEmpty(), "and says why it did not: " + message());
    }

    show(root, QString());
    if (shows("ppSavesList")){
        panel->content()->findChild<QComboBox*>()->setCurrentIndex(2);
        check(button("now")->isHidden(), "the save of a Switch is not copied like that of the emulator");
        press("use");
        check(shows("ppSavesList") && !message().isEmpty(), "without a connection nothing is sent: " + message());
        save_picture("save-copies-send.png");
    }
    panel->hide_panel();
    let_run();
    return failed;
}



}

template class RegisterUiStateQtWidget<AIPlaysAll::SaveCopiesWidget>;

}
