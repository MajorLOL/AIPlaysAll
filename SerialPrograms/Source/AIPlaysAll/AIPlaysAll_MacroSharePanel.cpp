/*  AIPlaysAll Macro Share Panel
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <memory>
#include <utility>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Qt/Options/ConfigWidget.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/Logging/Logger.h"
#include "Controllers/ControllerTypeStrings.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Macro.h"
#include "AIPlaysAll_MacroSharePanel.h"
#include "AIPlaysAll_Panel.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using ClaudePlays::GameId;
using ClaudePlays::PadKind;
using ClaudePlays::game_profile;



MacroShareOption::MacroShareOption(
    GameId p_game,
    std::function<MacroPage()> p_read, std::function<void(const MacroPage&)> p_fill_in
)
    : UiState<MacroShareOption, ConfigOption>(LockMode::LOCK_WHILE_RUNNING)
    , game(p_game)
    , read(std::move(p_read))
    , fill_in(std::move(p_fill_in))
    , m_running(false)
{
    if (game_profile(game).pad == PadKind::IPHONE_KEYBOARD){
        set_visibility(ConfigOptionState::HIDDEN);
    }
}
void MacroShareOption::report_program_state(bool program_is_running){
    m_running = program_is_running;
    ConfigOption::report_program_state(program_is_running);
}



namespace{

//  The option, as long as its page is there: a panel can still be open when
//  the page is gone.
struct Link{
    QPointer<QWidget> page;
    MacroShareOption* option = nullptr;

    MacroShareOption* get() const{
        return page == nullptr ? nullptr : option;
    }
};


//  The same text, with places to go on to the next line in a word (a path, a
//  line of ====) that is longer than "most": a label is never narrower than its
//  longest word, and the panel does not scroll sideways.
QString breakable(const QString& text, int most){
    QString out;
    int length = 0;
    for (const QChar c : text){
        if (c.isSpace() && c != QChar(0x00a0) && c != QChar(0x2007) && c != QChar(0x202f)){
            length = 0;
        }else if (length >= most && !c.isLowSurrogate() && !c.isMark()){
            out += QChar(0x200b);
            length = 0;
        }
        out += c;
        length++;
    }
    return out;
}

//  A text of the program, or of a file: never as HTML, and never translated
//  again (a picture can have the name of a button).
QLabel* plain_label(QWidget* parent, const char* name, const QString& text, int longest_word = 40){
    QLabel* label = new QLabel(parent);
    label->setObjectName(name);
    label->setProperty("ppNoTranslate", true);
    label->setTextFormat(Qt::PlainText);
    label->setText(breakable(text, longest_word));
    label->setWordWrap(true);
    if (QString(name) == "ppCardTitle"){
        QFont font = label->font();
        font.setBold(true);
        label->setFont(font);
    }
    return label;
}
QPushButton* small_button(QWidget* parent, const QString& text, bool primary = false){
    QPushButton* button = new QPushButton(text, parent);
    button->setObjectName(primary ? "ppPrimary" : "ppSecondary");
    return button;
}

struct PanelPage{
    QWidget* widget;
    QVBoxLayout* layout;
};
PanelPage make_page(QWidget* parent, const char* name){
    QWidget* page = new QWidget(parent);
    page->setObjectName(name);
    QVBoxLayout* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 8, 0);
    layout->setSpacing(10);
    return {page, layout};
}

//  Shows a page in the panel of the window of "in", in place of the page that
//  is there; in a window of its own only where there is no panel.
void show_page(QWidget* in, const QString& title, const std::function<QWidget*(QWidget* parent)>& make){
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
    dialog->resize(640, 560);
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

//  The card as high as the page wants now: something in it came or went.
void fit_panel(QWidget* page){
    QTimer::singleShot(0, page, [page]{
        PanelOverlay* panel = PanelOverlay::of(page);
        if (panel != nullptr && panel->content() == page){
            panel->show_panel(panel->title(), page);
        }
    });
}

//  The buttons "more" beside a button that closes the page.
void add_buttons(const PanelPage& page, const QString& close_text, const std::vector<QPushButton*>& more){
    QHBoxLayout* row = new QHBoxLayout();
    row->setSpacing(8);
    row->addStretch(1);
    QPushButton* close = small_button(page.widget, close_text);
    close->setProperty("ppClose", true);
    QObject::connect(close, &QPushButton::clicked, page.widget, [widget = page.widget]{
        close_page(widget);
    });
    row->addWidget(close);
    for (QPushButton* button : more){
        row->addWidget(button);
    }
    page.layout->addLayout(row);
}

QWidget* make_message_page(QWidget* parent, const QString& text){
    const PanelPage page = make_page(parent, "ppMacroMessage");
    page.layout->addWidget(plain_label(page.widget, "ppCardText", text));
    page.layout->addStretch(1);
    add_buttons(page, tr_ui("Close"), {});
    return page.widget;
}


//  "34 s", "2:05", "1:02:05".
QString time_text(uint64_t ms){
    const uint64_t seconds = (ms + 999) / 1000;
    if (seconds < 60){
        return QString("%1 s").arg((qulonglong)seconds);
    }
    const auto two = [](uint64_t number){
        return QString::number((qulonglong)number).rightJustified(2, '0');
    };
    if (seconds < 3600){
        return QString::number((qulonglong)(seconds / 60)) + ":" + two(seconds % 60);
    }
    return QString::number((qulonglong)(seconds / 3600)) + ":" + two(seconds / 60 % 60) + ":" + two(seconds % 60);
}

//  A button by the name of the pad of this page.
QString button_text(PadKind pad, const std::string& button){
    JsonObject step;
    step["buttons"] = button;
    step["ms"] = 0;
    const QString text = QString::fromStdString(describe_step(pad, step));
    return text.left(text.lastIndexOf(", "));
}

//  A line for each macro: its name, the steps, the time and the buttons.
QString macros_text(const std::vector<SharedMacro>& macros, PadKind pad){
    QStringList lines;
    for (const SharedMacro& macro : macros){
        QStringList buttons;
        for (const std::string& button : macro.buttons){
            buttons << button_text(pad, button);
        }
        QString line = tr_ui("Macro \"%1\": %2 steps, %3").arg(
            QString::fromStdString(macro.name), QString::number((qulonglong)macro.history.size()), time_text(macro.ms)
        );
        if (!buttons.isEmpty()){
            line += " (" + buttons.join(", ") + ")";
        }
        lines << line;
    }
    return lines.join("\n");
}

bool presses_home(const std::vector<SharedMacro>& macros){
    for (const SharedMacro& macro : macros){
        for (const std::string& button : macro.buttons){
            if (button == "HOME"){
                return true;
            }
        }
    }
    return false;
}

//  The pictures, small, with their names.
QWidget* make_pictures(QWidget* parent, const std::vector<SharedPicture>& pictures){
    const int COLUMNS = 4;
    QWidget* box = new QWidget(parent);
    box->setObjectName("ppMacroPictures");
    QGridLayout* grid = new QGridLayout(box);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(8);
    int at = 0;
    for (const SharedPicture& picture : pictures){
        const QImage image = to_QImage_ref(picture.cut).convertToFormat(QImage::Format_RGB32);
        QLabel* shown = new QLabel(box);
        shown->setAlignment(Qt::AlignCenter);
        shown->setPixmap(QPixmap::fromImage(
            image.scaled(QSize(150, 90), Qt::KeepAspectRatio, Qt::SmoothTransformation)
        ));
        QLabel* name = plain_label(box, "ppCardText", QString::fromStdString(picture.name), 16);
        name->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
        name->setMaximumWidth(160);
        grid->addWidget(shown, 2 * (at / COLUMNS), at % COLUMNS);
        grid->addWidget(name, 2 * (at / COLUMNS) + 1, at % COLUMNS);
        at++;
    }
    grid->setColumnStretch(COLUMNS, 1);
    return box;
}


QString downloads(){
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    return folder.isEmpty() ? QDir::homePath() : folder;
}
QString file_filter(){
    return tr_ui("Macros of AIPlaysAll") + " (*.json)";
}

//  A title as the name of a file, on every system.
QString file_name_of(const QString& title){
    QString name;
    for (const QChar c : title){
        name += c.category() == QChar::Other_Control || QString("<>:\"/\\|?*").contains(c) ? QChar('_') : c;
    }
    name = name.trimmed();
    while (name.endsWith('.')){
        name.chop(1);
    }
    return (name.isEmpty() ? QString("Macro") : name) + ".macro.json";
}


QWidget* make_saved_page(QWidget* parent, const QString& path, qint64 bytes){
    const PanelPage page = make_page(parent, "ppMacroSaved");
    page.layout->addWidget(plain_label(page.widget, "ppCardTitle", tr_ui("The file is ready.")));
    page.layout->addWidget(plain_label(
        page.widget, "ppCardText",
        QDir::toNativeSeparators(path) + QString(" (%1 KB)").arg((qlonglong)((bytes + 1023) / 1024))
    ));
    page.layout->addWidget(plain_label(
        page.widget, "ppCardText",
        tr_ui("Send it to somebody, or put it in the channel #games of our Discord. They add it with \"Add a macro from a "
            "file\" on their page of Macro.")
    ));
    page.layout->addStretch(1);
    QPushButton* folder = small_button(page.widget, tr_ui("Open the folder"));
    QObject::connect(folder, &QPushButton::clicked, page.widget, [path]{
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
    });
    QPushButton* discord = small_button(page.widget, tr_ui("Open our Discord"));
    QObject::connect(discord, &QPushButton::clicked, page.widget, []{
        QDesktopServices::openUrl(QUrl(QString::fromStdString(DISCORD_LINK_URL_PROGRAM)));
    });
    add_buttons(page, tr_ui("Close"), {folder, discord});
    return page.widget;
}


//  "Make a file to share".
QWidget* make_share_page(QWidget* parent, const Link& link){
    const PanelPage page = make_page(parent, "ppMacroShare");
    QWidget* const widget = page.widget;
    const GameId game = link.option->game;

    struct State{
        MacroPage page;
        MacroShare share;
    };
    std::shared_ptr<State> state = std::make_shared<State>();
    state->page = link.option->read();

    page.layout->addWidget(plain_label(widget, "ppCardText", tr_ui(
        "Everything that is needed goes into one file: the macros, the pictures they look for and the settings of "
        "this page. Another user of AIPlaysAll adds it on their page of Macro."
    )));

    QComboBox* what = new QComboBox(widget);
    what->setObjectName("ppMacroWhat");
    what->addItem(tr_ui("The macro \"%1\"").arg(QString::fromStdString(state->page.name)));
    what->addItem(tr_ui("The table \"Steps with pictures\" (rows: %1)").arg((qulonglong)state->page.steps.size()));
    what->setCurrentIndex(state->page.what == MacroPage::What::STEPS ? 1 : 0);
    page.layout->addWidget(what);

    QLineEdit* title = new QLineEdit(widget);
    title->setObjectName("ppMacroTitle");
    title->setMaxLength(MACRO_SHARE_TITLE);
    title->setPlaceholderText(tr_ui("Title: the game and what it does"));
    page.layout->addWidget(title);
    QPlainTextEdit* about = new QPlainTextEdit(widget);
    about->setObjectName("ppMacroAbout");
    about->setPlaceholderText(tr_ui(
        "For others: where in the game to start, the language of the game, and what they need for it."
    ));
    about->setTabChangesFocus(true);
    about->setFixedHeight(90);
    page.layout->addWidget(about);
    QLineEdit* author = new QLineEdit(widget);
    author->setObjectName("ppMacroAuthor");
    author->setMaxLength(MACRO_SHARE_AUTHOR);
    author->setPlaceholderText(tr_ui("Your name for others (may stay empty)"));
    page.layout->addWidget(author);

    QWidget* content = new QWidget(widget);
    QVBoxLayout* content_layout = new QVBoxLayout(content);
    content_layout->setContentsMargins(0, 0, 0, 0);
    content_layout->setSpacing(8);
    content_layout->addWidget(plain_label(content, "ppCardTitle", tr_ui("In the file")));
    QLabel* macros = plain_label(content, "ppCardText", QString());
    content_layout->addWidget(macros);
    QLabel* warning = plain_label(content, "ppCardText", tr_ui(
        "Everybody who gets the file sees these pictures. Is there a name or a code in one of them? Save that "
        "picture again with a box: only what is in the box goes along."
    ));
    content_layout->addWidget(warning);
    page.layout->addWidget(content);
    page.layout->addStretch(1);
    //  (Beside the button: that is where the user looks when it does nothing.)
    QLabel* problem = plain_label(widget, "ppAssistantProblem", QString());
    page.layout->addWidget(problem);

    QPushButton* save = small_button(widget, tr_ui("Save the file"), true);
    add_buttons(page, tr_ui("Cancel"), {save});

    const auto collect = [=]{
        state->page.what = what->currentIndex() == 1 ? MacroPage::What::STEPS : MacroPage::What::MACRO;
        QApplication::setOverrideCursor(Qt::WaitCursor);
        const QString wrong = collect_macro_share(global_logger_tagged(), state->page, state->share);
        QApplication::restoreOverrideCursor();
        problem->setText(breakable(wrong, 40));
        problem->setVisible(!wrong.isEmpty());
        content->setVisible(wrong.isEmpty());
        save->setEnabled(wrong.isEmpty());
        if (QWidget* old = content->findChild<QWidget*>("ppMacroPictures")){
            old->setObjectName("");
            old->hide();
            old->deleteLater();
        }
        if (!wrong.isEmpty()){
            return;
        }
        macros->setText(breakable(macros_text(state->share.macros, game_profile(game).pad), 40));
        warning->setVisible(!state->share.pictures.empty());
        if (!state->share.pictures.empty()){
            content_layout->insertWidget(2, make_pictures(content, state->share.pictures));
        }
    };
    collect();
    QObject::connect(what, &QComboBox::currentIndexChanged, widget, [collect, widget](int){
        collect();
        fit_panel(widget);
    });

    QObject::connect(save, &QPushButton::clicked, widget, [=]{
        MacroShare& share = state->share;
        share.title = title->text().trimmed();
        if (share.title.isEmpty()){
            problem->setText(tr_ui("Give it a title first: others see that before they add it."));
            problem->show();
            title->setFocus(Qt::OtherFocusReason);
            fit_panel(widget);
            return;
        }
        share.about = about->toPlainText().trimmed().left(MACRO_SHARE_ABOUT);
        share.author = author->text().trimmed();
        share.game = QString::fromStdString(game_profile(game).title);
        share.console = game_profile(game).console;
        const QByteArray bytes = write_macro_share(share);
        if (bytes.size() > MACRO_SHARE_BYTES){
            problem->setText(tr_ui("This is too much for one file."));
            problem->show();
            fit_panel(widget);
            return;
        }
        QPointer<QWidget> alive(widget);
        QString path = QFileDialog::getSaveFileName(
            widget, tr_ui("Save the file"), QDir(downloads()).filePath(file_name_of(share.title)), file_filter()
        );
        if (path.isEmpty() || alive == nullptr){
            return;
        }
        if (!path.endsWith(".json", Qt::CaseInsensitive)){
            path += ".macro.json";
        }
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()){
            problem->setText(tr_ui("The file cannot be written there. Choose another folder."));
            problem->show();
            fit_panel(widget);
            return;
        }
        show_page(widget, tr_ui("Make a file to share"), [&](QWidget* in){
            return make_saved_page(in, path, bytes.size());
        });
    });
    return widget;
}


//  The table as it is on a page that nobody touched, or without rows.
bool is_untouched(const std::vector<MacroStep>& steps){
    return steps.empty() || (
        steps.size() == 1 && steps[0].action == MacroStepAction::PLAY &&
        (steps[0].macro.empty() || steps[0].macro == "My macro")
    );
}

QWidget* make_added_page(QWidget* parent, const MacroShareAdded& added, bool filled_in){
    const PanelPage page = make_page(parent, "ppMacroAdded");
    page.layout->addWidget(plain_label(page.widget, "ppCardTitle", tr_ui("Added.")));
    QStringList lines;
    lines << tr_ui("Macros: %1. Pictures: %2.").arg((qulonglong)added.macros).arg((qulonglong)added.pictures);
    if (added.same > 0){
        lines << tr_ui("You had %1 of them already.").arg((qulonglong)added.same);
    }
    for (const auto& name : added.renamed){
        lines << tr_ui("\"%1\" is called \"%2\" here, as that name was taken.").arg(
            QString::fromStdString(name.first), QString::fromStdString(name.second)
        );
    }
    if (filled_in){
        lines << tr_ui("The page is filled in: put the game where the macro starts, and press Start.");
    }else if (added.page.what == MacroPage::What::MACRO){
        lines << tr_ui("To play it: pick Play, and fill in \"%1\" at \"Name of the macro\".").arg(
            QString::fromStdString(added.page.name)
        );
    }else{
        lines << tr_ui(
            "The table itself was not added, only its macros and pictures. To get the table too, add the file again and "
            "leave \"Fill in this page\" on."
        );
    }
    QLabel* text = plain_label(page.widget, "ppCardText", lines.join("\n"));
    text->setTextInteractionFlags(Qt::TextSelectableByMouse);
    page.layout->addWidget(text);
    page.layout->addStretch(1);
    add_buttons(page, tr_ui("Close"), {});
    return page.widget;
}


//  "Add a macro from a file": what is in it, before it is added.
QWidget* make_add_page(QWidget* parent, const Link& link, std::shared_ptr<const MacroShare> share){
    const PanelPage page = make_page(parent, "ppMacroAdd");
    QWidget* const widget = page.widget;
    const ClaudePlays::GameProfile& profile = game_profile(link.option->game);

    page.layout->addWidget(plain_label(widget, "ppCardTitle", share->title));
    QStringList origin;
    if (!share->author.isEmpty()){
        origin << tr_ui("Made by: %1").arg(share->author);
    }
    if (!share->game.isEmpty()){
        origin << tr_ui("Made for: %1").arg(share->game);
    }
    if (!origin.isEmpty()){
        page.layout->addWidget(plain_label(widget, "ppCardText", origin.join("\n")));
    }
    if (!share->about.isEmpty()){
        page.layout->addWidget(plain_label(widget, "ppCardText", share->about));
    }

    page.layout->addWidget(plain_label(widget, "ppCardTitle", tr_ui("In the file")));
    page.layout->addWidget(plain_label(widget, "ppCardText", macros_text(share->macros, profile.pad)));
    if (!share->pictures.empty()){
        page.layout->addWidget(make_pictures(widget, share->pictures));
        page.layout->addWidget(plain_label(widget, "ppCardText", tr_ui(
            "The macro looks for these pictures. If your screen looks different (another language, other colors), save "
            "them again on your console under the same names, or raise the percentage that may differ."
        )));
    }

    page.layout->addWidget(plain_label(widget, "ppCardTitle", tr_ui("Before you add it")));
    if (!share->console.empty() && share->console != profile.console){
        page.layout->addWidget(plain_label(widget, "ppCardText", tr_ui(
            "It was made for another console than this page is for. It presses the buttons at the same places, but the "
            "game can ask for others."
        )));
    }
    if (presses_home(share->macros)){
        page.layout->addWidget(plain_label(widget, "ppCardText", tr_ui(
            "It presses the HOME button: it can leave the game and open something else."
        )));
    }
    page.layout->addWidget(plain_label(widget, "ppCardText", tr_ui(
        "A macro presses the buttons as if you do it yourself: it can also throw something away or buy something. "
        "Add only what you trust, and stay with it the first time."
    )));

    QCheckBox* fill_in = new QCheckBox(tr_ui("Fill in this page with it, ready to play"), widget);
    fill_in->setObjectName("ppMacroFillIn");
    fill_in->setChecked(true);
    page.layout->addWidget(fill_in);
    QObject::connect(fill_in, &QCheckBox::toggled, widget, [widget]{
        fit_panel(widget);
    });
    if (share->page.has_settings){
        QLabel* settings = plain_label(widget, "ppCardText", tr_ui(
            "This also sets the rounds, the pause, the speed and when to stop as the maker had them."
        ));
        page.layout->addWidget(settings);
        QObject::connect(fill_in, &QCheckBox::toggled, settings, &QLabel::setVisible);
    }
    if (share->page.what == MacroPage::What::STEPS){
        QLabel* no_table = plain_label(widget, "ppCardText", tr_ui(
            "Without this you get the macros and the pictures, but not the table that plays them."
        ));
        no_table->hide();
        page.layout->addWidget(no_table);
        QObject::connect(fill_in, &QCheckBox::toggled, no_table, &QLabel::setHidden);
    }
    const std::vector<MacroStep> table = link.option->read().steps;
    if (share->page.what == MacroPage::What::STEPS && !is_untouched(table)){
        QLabel* replaces = plain_label(widget, "ppAssistantProblem", tr_ui(
            "This takes the place of your own table \"Steps with pictures\" (rows: %1). To keep it: cancel, pick \"Play the "
            "steps with pictures\" on the page, and press \"Save Table\" at the table that appears."
        ).arg((qulonglong)table.size()));
        page.layout->addWidget(replaces);
        QObject::connect(fill_in, &QCheckBox::toggled, replaces, &QLabel::setVisible);
    }
    QLabel* problem = plain_label(widget, "ppAssistantProblem", QString());
    problem->hide();
    page.layout->addWidget(problem);
    page.layout->addStretch(1);

    QPushButton* add = small_button(widget, tr_ui("Add it"), true);
    add_buttons(page, tr_ui("Cancel"), {add});
    QObject::connect(add, &QPushButton::clicked, widget, [=]{
        MacroShareOption* option = link.get();
        if (option != nullptr && option->running()){
            problem->setText(tr_ui("A program is running on this page. Stop it first."));
            problem->show();
            fit_panel(widget);
            return;
        }
        QApplication::setOverrideCursor(Qt::WaitCursor);
        const MacroShareAdded added = add_macro_share(global_logger_tagged(), *share);
        QApplication::restoreOverrideCursor();
        if (!added.problem.isEmpty()){
            problem->setText(breakable(added.problem, 40));
            problem->show();
            fit_panel(widget);
            return;
        }
        const bool filled_in = fill_in->isChecked() && option != nullptr;
        if (filled_in){
            option->fill_in(added.page);
        }
        show_page(widget, tr_ui("Add a macro from a file"), [&](QWidget* in){
            return make_added_page(in, added, filled_in);
        });
    });
    return widget;
}

//  Reads the file and shows what is in it, or what is wrong with it.
void show_file(QWidget* in, const Link& link, const QString& path){
    QString problem;
    std::shared_ptr<MacroShare> share = std::make_shared<MacroShare>();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)){
        problem = tr_ui("The file cannot be opened.");
    }else{
        QApplication::setOverrideCursor(Qt::WaitCursor);
        problem = read_macro_share(file.read(MACRO_SHARE_BYTES + 1), QFileInfo(path).fileName(), *share);
        QApplication::restoreOverrideCursor();
    }
    show_page(in, tr_ui("Add a macro from a file"), [&](QWidget* parent){
        return problem.isEmpty() ? make_add_page(parent, link, share) : make_message_page(parent, problem);
    });
}

}



class MacroShareWidget : public QWidget, public ConfigWidget{
public:
    using ParentState = MacroShareOption;

    MacroShareWidget(QWidget& parent, MacroShareOption& value)
        : QWidget(&parent)
        , ConfigWidget(value, *this)
    {
        QVBoxLayout* layout = new QVBoxLayout(this);
        layout->setContentsMargins(5, 5, 5, 5);
        QLabel* text = new QLabel(tr_ui(
            "<b>Share:</b> a macro, or the table with its pictures, goes into one file for another user of AIPlaysAll."
        ), this);
        text->setWordWrap(true);
        layout->addWidget(text);
        QHBoxLayout* row = new QHBoxLayout();
        QPushButton* make = new QPushButton(tr_ui("Make a file to share"), this);
        QPushButton* add = new QPushButton(tr_ui("Add a macro from a file"), this);
        make->setObjectName("ppMacroMakeFile");
        add->setObjectName("ppMacroAddFile");
        row->addWidget(make);
        row->addWidget(add);
        row->addStretch(1);
        layout->addLayout(row);

        const Link link{QPointer<QWidget>(this), &value};
        connect(make, &QPushButton::clicked, this, [this, link]{
            show_page(this, tr_ui("Make a file to share"), [&](QWidget* in){
                return make_share_page(in, link);
            });
        });
        connect(add, &QPushButton::clicked, this, [this, link]{
            const QString path = QFileDialog::getOpenFileName(
                this, tr_ui("Add a macro from a file"), downloads(), file_filter()
            );
            if (!path.isEmpty() && link.get() != nullptr){
                show_file(this, link, path);
            }
        });
    }
};



//  ---------------------------------------------------------------------
//  The check
//  ---------------------------------------------------------------------

int run_macro_share_panel_check(const QString& folder, QString& log){
    int failed = 0;
    const auto check = [&](bool ok, const QString& what){
        log += QString(ok ? "  ok: " : "  FAILED: ") + what + "\n";
        if (!ok){
            failed++;
        }
    };

    //  A macro and a picture in the folder of the macros, for as long as this takes.
    const std::string name = "AIPlaysAll panel test " + std::to_string(QCoreApplication::applicationPid());
    const auto remove_files = [&]{
        for (const std::string& each : {name, name + " 2"}){
            for (const std::string& path : {macro_path(each), macro_goal_path(each), macro_goal_box_path(each)}){
                QFile::remove(QString::fromStdString(path));
            }
        }
    };
    remove_files();
    QDir().mkpath(QFileInfo(QString::fromStdString(macro_path(name))).absolutePath());
    const auto write = [](const QString& path, const QByteArray& bytes){
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
    };
    check(write(QString::fromStdString(macro_path(name)),
        "{\"controller_class\": \"" +
        QByteArray::fromStdString(CONTROLLER_CLASS_STRINGS().get_string(ControllerClass::NintendoSwitch_ProController)) +
        "\", \"history\": ["
        "{\"buttons\": \"A\", \"ms\": 500}, {\"ms\": 65000}, {\"buttons\": \"HOME\", \"ms\": 100}]}"
    ), "a macro is written");
    {
        ImageRGB32 screen(1280, 720);
        for (size_t y = 0; y < screen.height(); y++){
            for (size_t x = 0; x < screen.width(); x++){
                screen.pixel(x, y) = 0xff000000 | (uint32_t)(((x / 5) & 0xff) << 16 | ((y / 3) & 0xff) << 8 | ((x + y) / 8 & 0xff));
            }
        }
        save_macro_goal(global_logger_tagged(), name, screen, ImageFloatBox(0.25, 0.25, 0.5, 0.25));
    }

    MacroPage now;
    now.name = name;
    now.until_goal = true;
    now.steps = {{MacroStepAction::WAIT, name, 10, name, ""}, {MacroStepAction::PLAY, "", 0, "not there", ""}};
    MacroPage filled;
    int fills = 0;
    MacroShareOption option(
        GameId::PLAYSTATION_3,
        [&]{ return now; },
        [&](const MacroPage& page){ filled = page; fills++; }
    );

    QWidget host;
    host.setAttribute(Qt::WA_DontShowOnScreen, true);
    host.resize(1100, 860);
    QVBoxLayout* host_layout = new QVBoxLayout(&host);
    MacroShareWidget* buttons = new MacroShareWidget(host, option);
    host_layout->addWidget(buttons);
    host_layout->addStretch(1);
    PanelOverlay* panel = new PanelOverlay(&host);
    host.show();
    const auto let_run = []{
        QApplication::processEvents();
        QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QApplication::processEvents();
    };
    const auto shows = [&](const char* page){
        let_run();
        return panel->is_open() && panel->content() != nullptr && panel->content()->objectName() == page;
    };
    const auto texts = [&]{
        QString all;
        for (const QLabel* label : panel->content()->findChildren<QLabel*>()){
            if (label->isVisible()){
                all += label->text() + "\n";
            }
        }
        return all;
    };
    const auto primary = [&]() -> QPushButton*{
        return panel->content()->findChild<QPushButton*>("ppPrimary");
    };
    const auto save_picture = [&](const char* file){
        if (!folder.isEmpty()){
            let_run();
            host.grab().save(folder + "/" + file);
        }
    };
    const Link link{QPointer<QWidget>(buttons), &option};

    //  Make a file.
    save_picture("macro-share-buttons.png");
    QPushButton* make = buttons->findChild<QPushButton*>("ppMacroMakeFile");
    check(make != nullptr && make->isEnabled(), "the button to make a file");
    if (make != nullptr){
        make->click();
    }
    check(shows("ppMacroShare"), "it opens in the panel of the window");
    if (!shows("ppMacroShare")){
        remove_files();
        return failed;
    }
    QString text = texts();
    check(text.contains("3") && text.contains("1:06") && text.contains("CIRCLE"), "the steps, the time and the buttons of the pad:\n" + text);
    check(panel->content()->findChild<QWidget*>("ppMacroPictures") != nullptr, "the picture that goes along");
    check(primary() != nullptr && primary()->isEnabled(), "it can be saved");
    save_picture("macro-share-make.png");
    if (primary() != nullptr){
        //  (Without a title it does not get to the window that asks where.)
        primary()->click();
        check(shows("ppMacroShare") && texts() != text, "it asks for a title");
    }
    QComboBox* what = panel->content()->findChild<QComboBox*>("ppMacroWhat");
    if (what != nullptr){
        what->setCurrentIndex(1);
    }
    let_run();
    check(what != nullptr && primary() != nullptr && !primary()->isEnabled(), "a table with a macro that is not there cannot be saved");
    check(texts().contains("not there"), "and the panel says which one");
    if (what != nullptr){
        what->setCurrentIndex(0);
    }
    let_run();
    check(primary() != nullptr && primary()->isEnabled(), "the macro alone can");

    show_page(&host, "Saved", [&](QWidget* in){ return make_saved_page(in, "/a/folder/Race.macro.json", 5000); });
    check(shows("ppMacroSaved") && texts().contains("Race.macro.json"), "where the file is");
    save_picture("macro-share-saved.png");

    //  Add it again, from a file.
    now.steps = {
        {MacroStepAction::WAIT, name, 10, name, ""}, {MacroStepAction::PAUSE, "", 5, "", ""}, {MacroStepAction::PLAY, "", 0, name, ""}
    };
    now.what = MacroPage::What::STEPS;
    MacroShare share;
    const QString problem = collect_macro_share(global_logger_tagged(), now, share);
    check(problem.isEmpty(), "the table is collected: " + problem);
    share.title = "<b>Win</b> the race";
    share.about = "Start at the garage.\nEnglish game.";
    share.author = "Somebody";
    share.game = "Xbox 360 games";
    share.console = "xbox360";
    const QString path = QDir::temp().filePath(QString::fromStdString(name) + ".json");
    check(write(path, write_macro_share(share)), "the file is written");
    remove_files();
    show_file(&host, link, path);
    QFile::remove(path);
    check(shows("ppMacroAdd"), "the panel shows what is in the file");
    if (shows("ppMacroAdd")){
        text = texts();
        check(text.contains("<b>Win</b> the race") && text.contains("Somebody") && text.contains("garage"), "the texts of the maker, as they are");
        check(panel->content()->findChild<QWidget*>("ppMacroPictures") != nullptr, "the pictures of the file");
        check(text.contains("CIRCLE") && !text.contains("(A"), "the buttons by the names of this pad");
        save_picture("macro-share-add.png");
        option.report_program_state(true);
        primary()->click();
        check(shows("ppMacroAdd") && fills == 0, "nothing is added while a program runs");
        option.report_program_state(false);
        primary()->click();
        check(shows("ppMacroAdded"), "it is added");
        check(
            fills == 1 && filled.what == MacroPage::What::STEPS && filled.steps.size() == 3 && filled.steps[0].picture == name,
            "and the page is filled in"
        );
        check(QFile::exists(QString::fromStdString(macro_path(name))), "the macro is in its folder");
        check(QFile::exists(QString::fromStdString(macro_goal_path(name))), "and the picture");
        save_picture("macro-share-added.png");
    }

    //  A line without a space, and a picture with the name of a button.
    {
        MacroShare long_text;
        long_text.title = QString(MACRO_SHARE_TITLE, 'W');
        long_text.about = QString(400, '=');
        long_text.author = QString(MACRO_SHARE_AUTHOR, 'W');
        long_text.page = now;
        long_text.pictures.emplace_back();
        long_text.pictures.back().name = "Cancel";
        long_text.pictures.back().cut = ImageRGB32(64, 36);
        long_text.pictures.back().cut.fill(0xff808080);
        const std::shared_ptr<const MacroShare> shared = std::make_shared<const MacroShare>(std::move(long_text));
        now.steps = {{MacroStepAction::WAIT, "own picture", 10, "own macro", ""}};
        show_page(&host, "Add", [&](QWidget* in){ return make_add_page(in, link, shared); });
        check(shows("ppMacroAdd"), "a file with a very long line");
        const auto fits = [&]{
            let_run();
            return panel->content()->width() <= panel->content()->parentWidget()->width();
        };
        check(fits(), "it stays in the card: " + QString::number(panel->content()->width()) +
            " of " + QString::number(panel->content()->parentWidget()->width()));
        save_picture("macro-share-long.png");
        bool translated = true;
        for (const QLabel* label : panel->content()->findChildren<QLabel*>()){
            if (label->text() == "Cancel"){
                translated = false;
            }
        }
        check(!translated, "the name of a picture is not translated");
        QCheckBox* fill_in = panel->content()->findChild<QCheckBox*>("ppMacroFillIn");
        check(fill_in != nullptr && texts().contains(tr_ui(
            "This takes the place of your own table \"Steps with pictures\" (rows: %1). To keep it: cancel, pick \"Play the "
            "steps with pictures\" on the page, and press \"Save Table\" at the table that appears."
        ).arg(1)), "it says that the user's own table goes");
        if (fill_in != nullptr){
            fill_in->setChecked(false);
            let_run();
            check(texts().contains(tr_ui(
                "Without this you get the macros and the pictures, but not the table that plays them."
            )), "and what is not added without it");
        }
        show_page(&host, "Saved", [&](QWidget* in){
            return make_saved_page(in, "/" + QString(300, 'W') + "/Race.macro.json", 5000);
        });
        check(shows("ppMacroSaved") && fits(), "a long path stays in the card");
    }

    show_file(&host, link, "/not/there.json");
    check(shows("ppMacroMessage"), "a file that is not there");
    panel->hide_panel();
    let_run();

    //  A panel that is still open when the page is gone.
    show_page(&host, "Add", [&](QWidget* in){ return make_add_page(in, link, std::make_shared<MacroShare>(std::move(share))); });
    delete buttons;
    if (shows("ppMacroAdd")){
        primary()->click();
        check(shows("ppMacroAdded") && fills == 1, "a page that is gone is not filled in");
    }
    panel->hide_panel();

    MacroShareOption phone(GameId::IPHONE, []{ return MacroPage(); }, [](const MacroPage&){});
    check(phone.visibility() == ConfigOptionState::HIDDEN, "not on the page of the iPhone");
    check(file_name_of("A: \"race\" 1/2.") == "A_ _race_ 1_2.macro.json", "a title as a file: " + file_name_of("A: \"race\" 1/2."));
    check(time_text(400) == "1 s" && time_text(3725000) == "1:02:05", "times");

    remove_files();
    return failed;
}



}

template class RegisterUiStateQtWidget<AIPlaysAll::MacroShareWidget>;

}
