/*  AIPlaysAll Update Window
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Common/Compiler.h"
#include <algorithm>
#include <optional>
#include <QButtonGroup>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPointer>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSettings>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include "Common/Cpp/Color.h"
#include "CommonFramework/Logging/Logger.h"
#include "Assistant/Assistant_Http.h"
#include "AIPlaysAll_Discord.h"
#include "AIPlaysAll_Host.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Panel.h"
#include "AIPlaysAll_Setup.h"
#include "AIPlaysAll_Theme.h"
#include "AIPlaysAll_Updater.h"
#include "AIPlaysAll_UpdateDialog.h"
#include "AIPlaysAll_Usage.h"
#include "AIPlaysAll_OldSettings.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace Assistant;


namespace{

QSettings update_settings(){
    return QSettings(QString::fromStdString(settings_store("Updates")), QSettings::IniFormat);
}

QString with_slash(QString path){
    path.replace('\\', '/');
    if (!path.isEmpty() && !path.endsWith('/')){
        path += '/';
    }
    return path;
}

QString megabytes(qint64 bytes){
    return QString::number((double)bytes / (1024.0 * 1024.0), 'f', bytes < 10 * 1024 * 1024 ? 1 : 0);
}

QLabel* paragraph(QWidget& parent, const QString& html){
    QLabel* label = new QLabel(html, &parent);
    label->setTextFormat(Qt::RichText);
    label->setWordWrap(true);
    label->setTextInteractionFlags(Qt::TextBrowserInteraction);
    label->setOpenExternalLinks(true);
    return label;
}

//  The other installations of this folder that run now (not this one).
QStringList other_running_installations(){
    QStringList running;
    InstanceRegistry registry(shared_base_path());
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (const InstanceInfo& info : registry.list(now, false)){
        if (info.running && info.id.toStdString() != current_instance()){
            running.push_back(info.name.isEmpty() ? tr_ui("Installation %1").arg(info.id) : info.name);
        }
    }
    return running;
}

//  A program runs in this installation now.
bool this_installation_runs(){
    InstanceRegistry registry(shared_base_path());
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (const InstanceInfo& info : registry.list(now, false)){
        if (info.running && info.id.toStdString() == current_instance()){
            return true;
        }
    }
    return false;
}

//  What a window or a check at the start keeps: the connection, and what
//  uses it (gone first).
class DownloadHolder : public QObject{
public:
    using QObject::QObject;
    ~DownloadHolder(){
        download.reset();
        check.reset();
        transport.reset();
    }
    std::unique_ptr<HttpTransport> transport;
    std::unique_ptr<UpdateDownload> download;
    std::unique_ptr<UpdateCheck> check;
};

//  True on the window while its download runs or the update is being
//  installed: the panel it is in does not close then (AIPlaysAll_Panel.h).
const char* BUSY_PROPERTY = "ppUpdateBusy";

//  The check before the start ran in this process (update_before_start()),
//  and whether it started an update.
bool g_checked_before_start = false;
bool g_update_started = false;

//  The newer build that a check found and that is not installed yet (Later,
//  or found while the window was open): the top bar shows it until it is
//  installed or skipped (newer_build()). Before 11 December 2026 only the
//  check at the start looked, so a window that stayed open for hours never
//  heard of the builds that came out meanwhile.
std::optional<UpdateResult> g_newer;
//  What the last check found, for the page with the settings: also a build
//  that was skipped.
std::optional<UpdateResult> g_found;
UpdateLook::State g_look = UpdateLook::State::NOT_YET;
QElapsedTimer g_looked;             //  since that check
QPointer<QObject> g_looking;        //  the check that runs now
constexpr qint64 LOOK_AGAIN_MS = 60 * 1000;

void note_look(const UpdateResult& result){
    g_looked.start();
    switch (result.state){
    case UpdateState::FAILED:
        //  (A newer build that was found before is still there.)
        g_look = g_found ? UpdateLook::State::NEWER : UpdateLook::State::FAILED;
        return;
    case UpdateState::NEWER_AVAILABLE:
        g_found = result;
        g_look = UpdateLook::State::NEWER;
        return;
    case UpdateState::LOCAL_BUILD:
        g_look = UpdateLook::State::OWN_BUILD;
        break;
    case UpdateState::NO_BUILDS:
    case UpdateState::UP_TO_DATE:
    case UpdateState::NEWER_THAN_PUBLISHED:
        g_look = UpdateLook::State::NEWEST;
        break;
    }
    g_found.reset();
}

//  The newest build that was written to the log as out, so the check every
//  half hour does not say it again.
int g_logged_newer = 0;
//  How often the open window asks GitHub again (60 requests an hour are
//  allowed without a key; this is 2).
constexpr int WATCH_MINUTES = 30;

void log_line(const std::string& text, Color color = COLOR_BLUE){
    global_logger_tagged().log("Updates: " + text, color);
}

//  A newer build that a check found goes to Discord once (tag Updates, the
//  option in the Discord panel): before 12 December 2026 it was only the
//  button in the top bar, which says nothing to someone away from the pc.
//  Once per build for every installation and every copy: the newest build
//  said is kept in the settings of the updates, which they all share, and is
//  read again just before (each installation checks on its own clock). Not
//  kept while no webhook would take it, so a webhook set up later still gets
//  the build that is out.
//  Also when this program has the newest build already (UP_TO_DATE): before
//  13 December 2026 only a check that found a newer build said it, so a
//  build that the check before the start installed (update_before_start(),
//  which comes before Discord is set up) was never said by anyone: the
//  program that then started was that build, and found "nothing newer".
//  The build whose Discord message the log last explained (sent, said
//  before, or why not), so the check every half hour says it once per build.
int g_discord_logged = 0;
void announce_on_discord(const UpdateResult& result){
    if (is_test_run()){
        return;
    }
    if (result.state != UpdateState::NEWER_AVAILABLE && result.state != UpdateState::UP_TO_DATE){
        return;
    }
    const QString latest = version_text(result.latest.build);
    const bool first_time = result.latest.build != g_discord_logged;
    g_discord_logged = result.latest.build;
    const std::string why_not = Discord::new_build_not_sent_reason();
    if (!why_not.empty()){
        if (first_time){
            log_line("build " + latest.toStdString() + " is not said in Discord: " + why_not + ".");
        }
        return;
    }
    QSettings settings = update_settings();
    settings.sync();
    const int said = version_number(settings.value("discord_said", QString()).toString());
    if (result.latest.build <= said){
        if (first_time){
            log_line("build " + latest.toStdString() + " was said in Discord before (by this or another installation).");
        }
        return;
    }
    settings.setValue("discord_said", version_text(result.latest.build));
    settings.sync();

    Discord::NewBuild build;
    build.build = version_text(result.latest.build).toStdString();
    build.date = result.latest.date.toStdString();
    if (result.current > 0 && result.current < result.latest.build){
        build.current = version_text(result.current).toStdString();
    }
    build.channel = channel_name(result.channel);
    build.page_url = result.page_url.toStdString();
    //  What is new since the build said last (only the newest when none was
    //  said yet), whatever build runs here.
    for (const ReleaseNotes& notes : result.recent_news){
        if (said > 0 ? notes.build <= said : notes.build != result.latest.build){
            continue;
        }
        for (const QString& item : notes.items){
            build.news.push_back(item.toStdString());
        }
    }
    log_line("build " + build.build + " is said in Discord (once).");
    Discord::new_build_out(build);
}

//  The build that last showed what is new in it (news_shown_after()), as a
//  version_number(); 0: none yet.
int news_seen_build(){
    return version_number(update_settings().value("news_seen", QString()).toString());
}
void set_news_seen_build(int build){
    QSettings settings = update_settings();
    settings.setValue("news_seen", version_text(build));
}

}


bool update_check_at_start(){
    return update_settings().value("check_at_start", true).toBool();
}
void set_update_check_at_start(bool on){
    QSettings settings = update_settings();
    settings.setValue("check_at_start", on);
}
UpdateChannel update_channel(){
    QSettings settings = update_settings();
    const QString chosen = settings.value("channel").toString();
    if (!chosen.isEmpty()){
        return channel_of_name(chosen);
    }
    //  Not chosen yet. A copy that ran before this build (news_seen is
    //  written at every copy's first start) followed the betas before there
    //  was a stable channel, and goes on doing so; a new copy follows the
    //  stable builds. Written down, so that neither its first start (which
    //  writes news_seen) nor an update changes it.
    const UpdateChannel channel = settings.contains("news_seen") ? UpdateChannel::BETA : UpdateChannel::STABLE;
    if (!is_test_run()){
        settings.setValue("channel", QString::fromLatin1(channel_name(channel)));
    }
    return channel;
}
void set_update_channel(UpdateChannel channel){
    QSettings settings = update_settings();
    settings.setValue("channel", QString::fromLatin1(channel_name(channel)));
}
QString skipped_update(){
    return update_settings().value("skipped", QString()).toString();
}
void set_skipped_update(const QString& build){
    QSettings settings = update_settings();
    settings.setValue("skipped", build);
}


UpdateTarget this_program(){
    UpdateTarget target;
    target.program = this_program_folder();
    target.data = with_slash(QString::fromStdString(shared_base_path()));
    //  Another installation than number 1 comes back in the main window, not as
    //  a window of its own (build 0.2.0.167 made two windows after an update).
    if (!is_main_instance()){
        target.restart = host_arguments(QString::fromStdString(current_instance()));
    }
    return target;
}


std::unique_ptr<QDialog> make_update_dialog(
    QWidget* parent, const UpdateResult& result, const UpdateTarget& target,
    HttpTransport* transport, bool at_start
){
    const ThemeColors& theme = theme_colors();
    const QColor link_color = theme.dark ? theme.accent : QColor(0x0b, 0x5c, 0xc4);
    const QString latest = version_text(result.latest.build);

    std::unique_ptr<QDialog> owner = std::make_unique<QDialog>(parent);
    QDialog& dialog = *owner;
    dialog.setObjectName("ppUpdateWindow");
    dialog.setWindowTitle(tr_ui("Update AIPlaysAll"));

    //  The connection and the download live as long as the window. The first
    //  child of the window: it goes before the widgets that it shows its
    //  progress in.
    DownloadHolder* holder = new DownloadHolder(&dialog);
    if (transport == nullptr){
        holder->transport = make_network_transport();
        transport = holder->transport.get();
    }
    holder->download = std::make_unique<UpdateDownload>(*transport);
    UpdateDownload* download = holder->download.get();

    QVBoxLayout* layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(26, 22, 26, 18);
    layout->setSpacing(12);

    QLabel* title = new QLabel(tr_ui("Build %1 is out").arg(latest), &dialog);
    title->setObjectName("ppUpdateTitle");
    title->setFont(display_font(34));
    layout->addWidget(title);

    QString facts = result.current > 0
        ? tr_ui("You have build %1.").arg(version_text(result.current))
        : tr_ui("You have a build without a number (a local build).");
    if (!result.latest.date.isEmpty()){
        facts += " " + tr_ui("Build %1 was published on %2.").arg(latest, result.latest.date);
    }
    if (result.latest.package_size > 0){
        facts += " " + tr_ui("The download is %1 MB.").arg(megabytes(result.latest.package_size));
    }
    facts = facts.toHtmlEscaped() + " <a href=\"" + result.page_url + "\" style=\"color: " + link_color.name() + "\">" +
        tr_ui("Open its page").toHtmlEscaped() + "</a>";
    layout->addWidget(paragraph(dialog, facts));

    //  What is new.
    QLabel* news_heading = new QLabel(tr_ui("What's new"), &dialog);
    news_heading->setObjectName("ppSectionTitle");
    QFont heading_font = news_heading->font();
    heading_font.setBold(true);
    news_heading->setFont(heading_font);
    layout->addWidget(news_heading);
    QScrollArea* news_area = new QScrollArea(&dialog);
    news_area->setWidgetResizable(true);
    news_area->setFrameShape(QFrame::NoFrame);
    news_area->setMinimumHeight(150);
    news_area->setMaximumHeight(300);
    QLabel* news = paragraph(dialog, result.news.empty()
        ? tr_ui("The release says nothing about what changed.").toHtmlEscaped()
        : news_html(result)
    );
    news->setObjectName("ppUpdateNews");
    news->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    news_area->setWidget(news);
    layout->addWidget(news_area, 1);

    //  How.
    const bool installable = can_install(result);
    const QString beside_folder = side_by_side_folder(target.program, result.latest.build);
    QRadioButton* replace = new QRadioButton(tr_ui("Update this copy"), &dialog);
    replace->setObjectName("ppUpdateReplace");
    QLabel* replace_text = paragraph(dialog, tr_ui(
        "AIPlaysAll closes, the new files take the place of the old ones, and it starts again. "
        "Your settings, installations, languages, pictures and logs stay as they are. "
        "If anything cannot be replaced, everything is put back as it was."
    ).toHtmlEscaped());
    replace_text->setObjectName("ppMuted");
    replace_text->setIndent(24);
    QRadioButton* beside = new QRadioButton(tr_ui("Install it next to this copy"), &dialog);
    beside->setObjectName("ppUpdateBeside");
    QLabel* beside_text = paragraph(dialog, tr_ui(
        "The new build goes into a folder of its own, %1, with a copy of your settings. "
        "This copy stays as it is, so you can use both and compare."
    ).arg(QDir::toNativeSeparators(QDir::cleanPath(beside_folder))).toHtmlEscaped());
    beside_text->setObjectName("ppMuted");
    beside_text->setIndent(24);
    QButtonGroup* how = new QButtonGroup(&dialog);
    how->addButton(replace);
    how->addButton(beside);
    replace->setChecked(true);
    layout->addWidget(replace);
    layout->addWidget(replace_text);
    layout->addWidget(beside);
    layout->addWidget(beside_text);

    QLabel* running = paragraph(dialog, QString());
    running->setObjectName("ppUpdateRunning");
    layout->addWidget(running);
    auto show_running = [running, replace]{
        const QStringList others = replace->isChecked() && !is_test_run() ? other_running_installations() : QStringList();
        //  Offered while a program runs here (the top bar shows a newer
        //  build at any time): installing stops it, Later lets it go on.
        const bool here = !is_test_run() && this_installation_runs();
        QStringList lines;
        if (here){
            lines.push_back(tr_ui("A program runs here now. Installing stops it; choose Later to let it run on.").toHtmlEscaped());
        }
        if (!others.isEmpty()){
            lines.push_back(tr_ui("These run now and are closed for the update: %1.").arg(others.join(", ")).toHtmlEscaped());
        }
        running->setVisible(!lines.isEmpty());
        running->setText(lines.join("<br>"));
    };
    show_running();
    QObject::connect(replace, &QRadioButton::toggled, running, show_running);

    QProgressBar* progress = new QProgressBar(&dialog);
    progress->setObjectName("ppUpdateProgress");
    progress->setTextVisible(false);
    progress->setRange(0, 1000);
    progress->setValue(0);
    progress->hide();
    layout->addWidget(progress);
    QLabel* status = paragraph(dialog, QString());
    status->setObjectName("ppUpdateStatus");
    layout->addWidget(status);
    if (!installable){
        status->setText((result.state != UpdateState::NEWER_AVAILABLE
            ? tr_ui("There is nothing newer to install.")
            : can_update_itself()
            ? tr_ui("This release does not list the SHA-256 of its package, so AIPlaysAll does not install it itself. Download it from its page.")
            : tr_ui("AIPlaysAll installs updates itself on Windows only. Download this one from its page.")
        ).toHtmlEscaped());
    }

    QCheckBox* at_start_box = new QCheckBox(tr_ui("Check for updates at the start and every half hour"), &dialog);
    at_start_box->setObjectName("ppUpdateAtStart");
    at_start_box->setChecked(update_check_at_start());
    QObject::connect(at_start_box, &QCheckBox::toggled, [](bool on){
        set_update_check_at_start(on);
    });
    layout->addWidget(at_start_box);

    QHBoxLayout* buttons = new QHBoxLayout();
    buttons->setSpacing(10);
    layout->addLayout(buttons);
    QPushButton* skip = nullptr;
    if (at_start){
        skip = new QPushButton(tr_ui("Skip this build"), &dialog);
        skip->setObjectName("ppUpdateSkip");
        buttons->addWidget(skip);
        QObject::connect(skip, &QPushButton::clicked, &dialog, [&dialog, latest]{
            set_skipped_update(latest);
            if (g_newer && version_text(g_newer->latest.build) == latest){
                g_newer.reset();    //  Out of the top bar.
            }
            dialog.reject();
        });
    }
    buttons->addStretch(1);
    QPushButton* later = new QPushButton(tr_ui("Later"), &dialog);
    later->setObjectName("ppUpdateLater");
    buttons->addWidget(later);
    QObject::connect(later, &QPushButton::clicked, &dialog, &QDialog::reject);
    QPushButton* start_new = new QPushButton(tr_ui("Start the new build"), &dialog);
    start_new->setObjectName("ppUpdateStartNew");
    start_new->hide();
    buttons->addWidget(start_new);
    QPushButton* install = new QPushButton(tr_ui("Install build %1").arg(latest), &dialog);
    install->setObjectName("ppUpdateInstall");
    install->setDefault(true);
    install->setEnabled(installable);
    buttons->addWidget(install);

    QDialog* dialog_pointer = &dialog;
    QObject::connect(install, &QPushButton::clicked, &dialog, [=]{
        if (download->running()){
            return;
        }
        const bool in_place = replace->isChecked();
        install->setEnabled(false);
        replace->setEnabled(false);
        beside->setEnabled(false);
        if (skip != nullptr){
            skip->setEnabled(false);
        }
        dialog_pointer->setProperty(BUSY_PROPERTY, true);
        later->setEnabled(false);
        progress->show();
        progress->setValue(0);
        log_line("downloading build " + latest.toStdString() + (in_place ? " to update this copy." : " to install it next to this copy."));

        const QString folder = updates_folder(target.data) + latest + "/";
        download->start(
            result.package_url, result.latest.package_sha256, result.latest.package_size, folder,
            [=](UpdateDownload::Stage stage, qint64 done, qint64 total){
                switch (stage){
                case UpdateDownload::Stage::DOWNLOADING:
                    if (total > 0){
                        progress->setRange(0, 1000);
                        progress->setValue((int)std::min<qint64>(1000, done * 1000 / total));
                        status->setText(tr_ui("Downloading: %1 of %2 MB").arg(megabytes(done), megabytes(total)));
                    }else{
                        progress->setRange(0, 0);
                        status->setText(tr_ui("Downloading: %1 MB").arg(megabytes(done)));
                    }
                    break;
                case UpdateDownload::Stage::CHECKING:
                    status->setText(tr_ui("Checking the SHA-256 of the download..."));
                    break;
                case UpdateDownload::Stage::UNPACKING:
                    progress->setRange(0, 0);
                    status->setText(tr_ui("Unpacking..."));
                    break;
                default:
                    progress->setRange(0, 1000);
                    progress->setValue(1000);
                    break;
                }
            },
            [=](bool ok, const QString& error, const QString& package){
                if (!ok){
                    log_line("the download of build " + latest.toStdString() + " failed: " + error.toStdString(), COLOR_RED);
                    progress->hide();
                    status->setText(tr_ui("Not installed: %1").arg(error).toHtmlEscaped());
                    dialog_pointer->setProperty(BUSY_PROPERTY, false);
                    later->setEnabled(true);
                    install->setEnabled(true);
                    replace->setEnabled(true);
                    beside->setEnabled(true);
                    if (skip != nullptr){
                        skip->setEnabled(true);
                    }
                    return;
                }
                log_line("build " + latest.toStdString() + " is downloaded, checked and unpacked in " + package.toStdString());

                if (!in_place){
                    QString why;
                    bool sign_in_again = false;
                    if (!install_side_by_side(package, beside_folder, target.data, why, target.program, &sign_in_again)){
                        log_line("installing next to this copy failed: " + why.toStdString(), COLOR_RED);
                        status->setText(tr_ui("Not installed: %1").arg(why).toHtmlEscaped());
                        dialog_pointer->setProperty(BUSY_PROPERTY, false);
                        later->setEnabled(true);
                        install->setEnabled(true);
                        replace->setEnabled(true);
                        beside->setEnabled(true);
                        return;
                    }
                    dialog_pointer->setProperty(BUSY_PROPERTY, false);
                    later->setEnabled(true);
                    QDir(folder).removeRecursively();
                    log_line("build " + latest.toStdString() + " is installed in " + beside_folder.toStdString());
                    QString installed = tr_ui("Build %1 is installed in %2. This copy stays as it is.")
                        .arg(latest, QDir::toNativeSeparators(QDir::cleanPath(beside_folder)));
                    if (sign_in_again){
                        installed += " " + tr_ui("In the new one, sign in with ChatGPT again: a sign-in works in one copy.");
                    }
                    status->setText(installed.toHtmlEscaped());
                    later->setText(tr_ui("Close"));
                    start_new->show();
                    QObject::connect(start_new, &QPushButton::clicked, dialog_pointer, [=]{
                        if (!target.dry_run){
                            QProcess::startDetached(beside_folder + PROGRAM_FILE_NAME, QStringList(), beside_folder);
                        }
                        dialog_pointer->accept();
                    });
                    return;
                }

                if (target.dry_run){
                    dialog_pointer->setProperty(BUSY_PROPERTY, false);
                    later->setEnabled(true);
                    status->setText(tr_ui("Ready: AIPlaysAll closes now and starts again as build %1.").arg(latest).toHtmlEscaped());
                    return;
                }
                QString why;
                if (!start_apply_update(package, target.program, target.data, result.latest.build, target.restart, why)){
                    log_line("the update could not be started: " + why.toStdString(), COLOR_RED);
                    status->setText(tr_ui("Not installed: %1").arg(why).toHtmlEscaped());
                    dialog_pointer->setProperty(BUSY_PROPERTY, false);
                    later->setEnabled(true);
                    install->setEnabled(true);
                    replace->setEnabled(true);
                    beside->setEnabled(true);
                    return;
                }
                g_update_started = true;
                status->setText(tr_ui("Ready: AIPlaysAll closes now and starts again as build %1.").arg(latest).toHtmlEscaped());
                log_line("closing for the update to build " + latest.toStdString());
                //  The other installations of this folder and the overview use
                //  the same files: they close too.
                InstanceRegistry registry(shared_base_path());
                for (const InstanceInfo& info : registry.list(QDateTime::currentMSecsSinceEpoch(), false)){
                    if (info.running && info.id.toStdString() != current_instance()){
                        close_instance(info.id);
                    }
                }
                close_instances_overview();
                QTimer::singleShot(800, dialog_pointer, [dialog_pointer]{
                    dialog_pointer->close();
                    close_instance_windows();
                });
            }
        );
    });

    return owner;
}


namespace{

//  A short message in the panel of the window (as the other panels: no window
//  of its own); a message box when that window has no panel.
void show_notice(QWidget* window, const QString& text, bool warning){
    PanelOverlay* panel = PanelOverlay::of(window);
    if (panel == nullptr){
        if (warning){
            QMessageBox::warning(window, tr_ui("Update AIPlaysAll"), text);
        }else{
            QMessageBox::information(window, tr_ui("Update AIPlaysAll"), text);
        }
        return;
    }
    QWidget* notice = new QWidget();
    notice->setObjectName("ppUpdateNotice");
    QVBoxLayout* layout = new QVBoxLayout(notice);
    layout->setContentsMargins(8, 4, 8, 4);
    layout->setSpacing(14);
    QLabel* label = new QLabel(text, notice);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    layout->addWidget(label);
    QHBoxLayout* buttons = new QHBoxLayout();
    buttons->addStretch(1);
    QPushButton* ok = new QPushButton(tr_ui("OK"), notice);
    ok->setDefault(true);
    buttons->addWidget(ok);
    layout->addLayout(buttons);
    QPointer<PanelOverlay> panel_pointer(panel);
    QObject::connect(ok, &QPushButton::clicked, panel, [panel_pointer]{
        if (panel_pointer != nullptr){
            panel_pointer->hide_panel();
        }
    });
    PanelOverlay::Options options;
    options.own = true;
    panel->show_panel(tr_ui("Update AIPlaysAll"), notice, options);
    if (panel->content() != notice){
        delete notice;      //  An update is busy in the panel: it stays.
    }
}

//  After an update: "text" and what is new in the builds of "news" (the
//  points of their releases), in the panel of the window. So a tester sees
//  what the build that runs now fixes, without asking.
void show_whats_new(QWidget* window, const QString& text, const UpdateResult& news){
    PanelOverlay* panel = PanelOverlay::of(window);
    if (panel == nullptr){
        show_notice(window, text, false);
        return;
    }
    QWidget* notice = new QWidget();
    notice->setObjectName("ppUpdateNotice");
    QVBoxLayout* layout = new QVBoxLayout(notice);
    layout->setContentsMargins(8, 4, 8, 4);
    layout->setSpacing(10);
    QLabel* label = new QLabel(text, notice);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    layout->addWidget(label);

    QLabel* heading = new QLabel(tr_ui("What's new"), notice);
    heading->setObjectName("ppSectionTitle");
    QFont heading_font = heading->font();
    heading_font.setBold(true);
    heading->setFont(heading_font);
    layout->addWidget(heading);
    QScrollArea* area = new QScrollArea(notice);
    area->setWidgetResizable(true);
    area->setFrameShape(QFrame::NoFrame);
    area->setMinimumHeight(150);
    area->setMaximumHeight(400);
    QLabel* points = paragraph(*notice, news_html(news));
    points->setObjectName("ppUpdateNews");
    points->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    area->setWidget(points);
    layout->addWidget(area, 1);

    QHBoxLayout* buttons = new QHBoxLayout();
    buttons->addStretch(1);
    QPushButton* ok = new QPushButton(tr_ui("OK"), notice);
    ok->setDefault(true);
    buttons->addWidget(ok);
    layout->addLayout(buttons);
    QPointer<PanelOverlay> panel_pointer(panel);
    QObject::connect(ok, &QPushButton::clicked, panel, [panel_pointer]{
        if (panel_pointer != nullptr){
            panel_pointer->hide_panel();
        }
    });
    PanelOverlay::Options options;
    options.own = true;
    panel->show_panel(tr_ui("Update AIPlaysAll"), notice, options);
    if (panel->content() != notice){
        delete notice;      //  An update is busy in the panel: it stays.
    }
}

}


//  Asks GitHub whether a newer build is out, in the background. AT_START:
//  the check a while after the window is up, that opens the update in the
//  panel; later checks (every half hour, and the page with the settings) only
//  put it in the top bar, so a program that runs is not covered or stopped.
enum class Asked{
    AT_START,
    WATCH,
    SETTINGS,
};
static void check_for_newer(
    QPointer<QWidget> pointer, const QString& project_url, const QString& build, Asked asked,
    HttpTransport* transport = nullptr
){
    if (pointer == nullptr){
        return;
    }
    DownloadHolder* holder = new DownloadHolder(pointer);
    if (transport == nullptr){
        holder->transport = make_network_transport();
        transport = holder->transport.get();
    }
    holder->check = std::make_unique<UpdateCheck>(*transport, project_url, build, update_channel());
    QPointer<QObject> holder_pointer(holder);
    g_looking = holder;
    holder->check->start([pointer, holder_pointer, asked](const UpdateResult& result){
        //  Not here: this runs inside the connection.
        if (holder_pointer != nullptr){
            holder_pointer->deleteLater();
        }
        if (g_looking == holder_pointer){
            g_looking.clear();
        }
        note_look(result);
        const bool at_start = asked == Asked::AT_START;
        //  (Discord hears it from installation 1.)
        const bool announce = asked != Asked::SETTINGS || is_main_instance();
        const char* when = at_start ? "the check at the start" : asked == Asked::WATCH ? "the check of every half hour" : "the check of the settings";
        if (result.state == UpdateState::FAILED){
            log_line(std::string(when) + " failed: " + result.error.toStdString());
            return;
        }
        if (result.state != UpdateState::NEWER_AVAILABLE){
            //  (The channel may have been switched to the betas meanwhile.)
            g_newer.reset();
            //  The newest build may be this one, installed before the start:
            //  Discord has not heard of it yet.
            if (announce){
                announce_on_discord(result);
            }
            if (asked != Asked::WATCH){
                log_line(std::string(when) + " found nothing newer (" + channel_name(result.channel) + " builds).");
            }
            return;
        }
        const QString latest = version_text(result.latest.build);
        if (latest == skipped_update()){
            if (result.latest.build != g_logged_newer){
                g_logged_newer = result.latest.build;
                log_line("build " + latest.toStdString() + " is out, but was skipped: not offered.");
            }
            g_newer.reset();
            return;
        }
        g_newer = result;
        if (announce){
            announce_on_discord(result);
        }
        if (result.latest.build != g_logged_newer){
            g_logged_newer = result.latest.build;
            log_line(
                "build " + latest.toStdString() + " is out (" + when + ")" +
                (at_start ? "." : ": shown in the side bar, Update " + latest.toStdString() + ".")
            );
        }
        if (at_start && pointer != nullptr){
            //  The window has a connection of its own.
            show_update_dialog(pointer, result, true);
        }
    });
}


void show_update_dialog(QWidget* parent, const UpdateResult& result, bool at_start){
    //  In the panel of the main window, as About and the other panels: one
    //  program, one window. Later, not now: this may be called by a button of
    //  the panel that is open (About), which the panel then puts away.
    QPointer<PanelOverlay> panel(PanelOverlay::of(parent));
    if (panel != nullptr){
        QTimer::singleShot(0, panel.data(), [panel, result, at_start]{
            if (panel == nullptr){
                return;
            }
            std::unique_ptr<QDialog> dialog = make_update_dialog(panel, result, this_program(), nullptr, at_start);
            QPointer<QDialog> raw(dialog.release());
            //  "Later", "Skip this build" and Esc end the window: the panel goes with it.
            //  (Esc while it is busy: the window was hidden by it and comes back.)
            QObject::connect(raw.data(), &QDialog::finished, panel.data(), [panel, raw]{
                if (raw != nullptr && raw->property(BUSY_PROPERTY).toBool()){
                    raw->show();
                    return;
                }
                if (panel != nullptr){
                    panel->hide_panel();
                }
            });
            PanelOverlay::Options options;
            options.own = true;
            options.keep_open = [raw]{
                return raw != nullptr && raw->property(BUSY_PROPERTY).toBool();
            };
            panel->show_panel(tr_ui("Update AIPlaysAll"), raw.data(), options);
            //  Another panel was there and has to stay (an update is busy): this one goes.
            if (panel->content() != raw.data()){
                raw->deleteLater();
            }
        });
        return;
    }

    //  No main window with a panel (About as a window of its own): a window.
    std::unique_ptr<QDialog> dialog = make_update_dialog(parent, result, this_program(), nullptr, at_start);
    QDialog* raw = dialog.release();
    raw->setMinimumWidth(600);
    raw->setAttribute(Qt::WA_DeleteOnClose, true);
    raw->show();
    raw->raise();
    raw->activateWindow();
}


namespace{

//  Waits until the user looks at the window of this installation, with no
//  panel open in it, and shows what is new there. Each installation has one
//  of these after an update; the first that shows it writes it down, and the
//  others end.
class WhatsNewOnce : public QObject{
public:
    WhatsNewOnce(
        QWidget* window, const QString& project_url, int build, bool updated, const QString& done_text,
        WhatsNewSource source
    )
        : QObject(window)
        , m_window(window)
        , m_project_url(project_url)
        , m_build(build)
        , m_updated(updated)
        , m_done_text(done_text)
        , m_source(std::move(source))
    {
        m_timer.setInterval(m_source.look_ms);
        connect(&m_timer, &QTimer::timeout, this, [this]{
            look();
        });
        m_timer.start();
    }
    ~WhatsNewOnce(){
        m_check.reset();
        m_own_transport.reset();
    }

private:
    void look(){
        const int after = news_shown_after(m_source.seen(), m_build, m_updated);
        if (after < 0){
            end();      //  Another installation showed it.
            return;
        }
        PanelOverlay* panel = PanelOverlay::of(m_window);
        if (!m_source.on_screen(m_window) || (panel != nullptr && panel->is_open())){
            return;
        }
        if (m_news){
            show();
        }else if (m_check == nullptr){
            ask(after);
        }
    }
    void ask(int after){
        HttpTransport* transport = m_source.transport;
        if (transport == nullptr){
            m_own_transport = make_network_transport();
            transport = m_own_transport.get();
        }
        m_check = std::make_unique<UpdateCheck>(*transport, m_project_url, version_text(after), UpdateChannel::DEV);
        m_check->start([this](const UpdateResult& answer){
            UpdateResult news = answer;
            news.news.erase(
                std::remove_if(news.news.begin(), news.news.end(), [this](const ReleaseNotes& notes){
                    return notes.build > m_build;
                }),
                news.news.end()
            );
            if (answer.state == UpdateState::FAILED || news.news.empty()){
                log_line("what is new in build " + version_text(m_build).toStdString() + " could not be read: " + answer.error.toStdString());
                if (m_updated){
                    show_notice(m_window, m_done_text, false);
                }
                end();
                return;
            }
            //  The user may have gone to another installation meanwhile.
            m_news = std::move(news);
            look();
        });
    }
    void show(){
        m_source.set_seen(m_build);
        log_line("shows what is new in " + std::to_string(m_news->news.size()) + " build(s) up to " + version_text(m_build).toStdString() + ".");
        show_whats_new(m_window, m_done_text, *m_news);
        end();
    }
    //  (Not at once: this may run inside the connection.)
    void end(){
        m_timer.stop();
        deleteLater();
    }

    QWidget* m_window;      //  (Its parent: it is there as long as this is.)
    const QString m_project_url;
    const int m_build;
    const bool m_updated;
    const QString m_done_text;
    const WhatsNewSource m_source;
    QTimer m_timer;
    std::unique_ptr<HttpTransport> m_own_transport;
    std::unique_ptr<UpdateCheck> m_check;
    std::optional<UpdateResult> m_news;
};

}


void show_whats_new_once(
    QWidget* window, const QString& project_url, const QString& build, bool updated,
    WhatsNewSource source
){
    if (!source.on_screen){
        source.on_screen = window_on_screen;
    }
    if (!source.seen){
        source.seen = news_seen_build;
        source.set_seen = set_news_seen_build;
    }
    const int this_build = build_of_this_program(build);
    if (window == nullptr || news_shown_after(source.seen(), this_build, updated) < 0){
        return;
    }
    const QString text = (updated ? tr_ui("AIPlaysAll is updated to build %1.") : tr_ui("This is build %1 now."))
        .arg(version_text(this_build));
    new WhatsNewOnce(window, project_url, this_build, updated, text, std::move(source));
}


void start_update_check_at_start(QWidget* window, const QString& project_url, const QString& build){
    if (window == nullptr || is_test_run()){
        return;
    }
    if (!is_main_instance()){
        //  The rest is for installation 1 alone.
        show_whats_new_once(window, project_url, build, false);
        return;
    }
    //  Settles which builds this copy follows before anything below writes
    //  news_seen (update_channel() tells a new copy by its absence).
    (void)update_channel();
    const QString data = with_slash(QString::fromStdString(shared_base_path()));

    //  How the last update went.
    bool ok = false;
    QString updated_build;
    QString message;
    const bool had_outcome = take_update_outcome(data, ok, updated_build, message);

    //  What earlier updates left in Updates/ (about 500 MB a build): at every
    //  start, not only right after an update. Right after one the step that
    //  installed it can still hold its files (they stayed then, build after
    //  build), so once more a while later. A folder changed in the last 10
    //  minutes is a download going on: it stays.
    clean_old_updates(data, 10 * 60);
    QTimer::singleShot(15 * 60 * 1000, window, [data]{
        clean_old_updates(data, 10 * 60);
    });

    if (had_outcome){
        if (ok){
            log_line("this is build " + updated_build.toStdString() + " now: the update worked.");
        }else{
            log_line("the update to build " + updated_build.toStdString() + " failed: " + message.toStdString(), COLOR_RED);
            QPointer<QWidget> pointer(window);
            QTimer::singleShot(1500, window, [pointer, message]{
                if (pointer != nullptr){
                    show_notice(pointer, message, true);
                }
            });
        }
    }

    //  What is new since the build that ran before (updated by the program,
    //  or unpacked by hand), once: from the releases, so a tester sees which
    //  problems this build fixes. Without an answer: the short message only,
    //  and the news comes at the next start.
    const int this_build = build_of_this_program(build);
    const bool updated = had_outcome && ok;
    const int seen = news_seen_build();
    if (news_shown_after(seen, this_build, updated) >= 0){
        show_whats_new_once(window, project_url, build, updated);
    }else if (this_build > 0 && seen != this_build){
        set_news_seen_build(this_build);    //  The first start, or an older build: nothing to show.
        if (updated){
            QPointer<QWidget> pointer(window);
            const QString done_text = tr_ui("AIPlaysAll is updated to build %1.").arg(updated_build);
            QTimer::singleShot(1500, window, [pointer, done_text]{
                if (pointer != nullptr){
                    show_notice(pointer, done_text, false);
                }
            });
        }
    }

    if (build_of_this_program(build) == 0){
        return;     //  A local build or one of a pull request: nothing to compare.
    }

    //  A while after the window is up, so that the start is not slower; not
    //  again when the check before the start just asked.
    QPointer<QWidget> pointer(window);
    if (!g_checked_before_start){
        QTimer::singleShot(5000, window, [pointer, project_url, build]{
            if (pointer != nullptr && update_check_at_start()){
                check_for_newer(pointer, project_url, build, Asked::AT_START);
            }
        });
    }

    //  Then every half hour for as long as the window is open, also while a
    //  program runs: a newer build is shown in the top bar (newer_build()),
    //  and nothing opens over the program. "Check for updates..." off: no
    //  checks of its own (it is read each time, so the switch counts at once).
    QTimer* watch = new QTimer(window);
    watch->setInterval(WATCH_MINUTES * 60 * 1000);
    QObject::connect(watch, &QTimer::timeout, window, [pointer, project_url, build]{
        if (pointer != nullptr && update_check_at_start()){
            check_for_newer(pointer, project_url, build, Asked::WATCH);
        }
    });
    watch->start();
}


QString newer_build(){
    if (!g_newer){
        return QString();
    }
    return version_text(g_newer->latest.build);
}

//  What a button offers: the build of the top bar, else one that was skipped.
static const UpdateResult* offered(){
    return g_newer ? &*g_newer : g_found ? &*g_found : nullptr;
}

QString newer_build_tip(){
    const UpdateResult* offer = offered();
    if (offer == nullptr){
        return QString();
    }
    QStringList lines;
    lines << tr_ui("Build %1 is out.").arg(version_text(offer->latest.build));
    //  The newest build first: its first points (at most 4 over all).
    int left = 4;
    for (const ReleaseNotes& notes : offer->news){
        for (const QString& item : notes.items){
            if (left-- <= 0){
                break;
            }
            lines << QString::fromUtf8("\xe2\x80\xa2 ") + item;
        }
        if (left <= 0){
            break;
        }
    }
    lines << tr_ui("Click: all that is new, with Install and Later. Nothing installs by itself, and a program that runs keeps running.");
    return lines.join("\n");
}

void show_newer_build(QWidget* window){
    const UpdateResult* offer = offered();
    if (offer == nullptr || window == nullptr){
        return;
    }
    log_line("build " + version_text(offer->latest.build).toStdString() + " is offered (a button of the window).");
    show_update_dialog(window, *offer, true);
}


void look_for_update(
    QWidget* window, const QString& project_url, const QString& build, bool pressed,
    HttpTransport* transport
){
    if (window == nullptr || (transport == nullptr && is_test_run()) || g_looking != nullptr){
        return;
    }
    if (build_of_this_program(build) == 0){
        g_look = UpdateLook::State::OWN_BUILD;
        return;
    }
    const bool known = g_look == UpdateLook::State::NEWEST || g_look == UpdateLook::State::NEWER;
    if (!pressed && known && g_looked.isValid() && g_looked.elapsed() < LOOK_AGAIN_MS){
        return;
    }
    check_for_newer(window, project_url, build, Asked::SETTINGS, transport);
}

UpdateLook update_look(){
    UpdateLook out;
    out.state = g_look;
    if (g_found){
        out.state = UpdateLook::State::NEWER;
        out.build = version_text(g_found->latest.build);
        out.skipped = !g_newer;
    }else if (g_looking != nullptr){
        out.state = UpdateLook::State::LOOKING;
    }
    return out;
}



bool update_before_start(const QString& project_url, const QString& build){
    if (is_test_run() || !is_main_instance() || is_overview_process() || !update_check_at_start()){
        return false;
    }
    if (build_of_this_program(build) == 0){
        return false;     //  A local build or one of a pull request: nothing to compare.
    }
    g_checked_before_start = true;

    //  The answer, or nothing after a few seconds (no network): the start goes on.
    std::unique_ptr<HttpTransport> transport = make_network_transport();
    UpdateCheck check(*transport, project_url, build, update_channel());
    UpdateResult result;
    bool answered = false;
    QEventLoop loop;
    check.start([&](const UpdateResult& answer){
        result = answer;
        answered = true;
        loop.quit();
    });
    QTimer::singleShot(4000, &loop, &QEventLoop::quit);
    loop.exec();
    if (!answered){
        log_line("the check before the start got no answer within 4 s: the start goes on.");
        return false;
    }
    note_look(result);
    if (result.state == UpdateState::FAILED){
        log_line("the check before the start failed: " + result.error.toStdString());
        return false;
    }
    if (result.state != UpdateState::NEWER_AVAILABLE){
        log_line("the check before the start found nothing newer.");
        return false;
    }
    const QString latest = version_text(result.latest.build);
    log_line("build " + latest.toStdString() + " is out (checked before the start).");
    if (latest == skipped_update()){
        log_line("build " + latest.toStdString() + " was skipped: not offered.");
        return false;
    }

    //  A window of its own: there is no main window yet.
    std::unique_ptr<QDialog> dialog = make_update_dialog(nullptr, result, this_program(), transport.get(), true);
    dialog->setMinimumWidth(600);
    dialog->setWindowFlag(Qt::WindowStaysOnTopHint, true);
    dialog->exec();
    dialog.reset();
    if (g_update_started){
        log_line("the program ends for the update, before the start.");
    }else if (skipped_update() != latest){
        //  Later: the top bar keeps offering it.
        g_newer = result;
        g_logged_newer = result.latest.build;
    }
    return g_update_started;
}


}
}
